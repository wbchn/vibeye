"""Host daemon orchestration for the v2 state and MQTT contracts."""
from __future__ import annotations

import time
import uuid
import json
import stat
import tempfile
import os
from collections import deque
from threading import RLock
from typing import Any, Dict, List

from .adapters import ClaudeAdapter, CodexAdapter, HookAdapter, PaseoAdapter
from .model import SessionObservation, now_iso
from .privacy import PrivacyProjector
from .sources import collect_files
from .store import ObservationStore, StateReducer
from .usage import CodexDailyTokenTracker, UnavailableCodexUsageProvider


class Monitor:
    def __init__(self, config, publisher, adapters=None, usage_provider=None):
        self.config = config
        self.publisher = publisher
        self.host_id = str(config.get("host_id") or config.get("device_id") or "host")
        self.store = ObservationStore()
        self.reducer = StateReducer(config.get("max_sessions", 6), config.get("retention_hours", 24))
        self.projector = PrivacyProjector(self.host_id, int(config.get("snapshot_max_bytes", 8192)))
        sources = config.get("sources", {})
        hook_spool = os.path.expanduser(str(sources.get("hook_spool", "~/.vibeye/events.jsonl")))
        self.hooks = HookAdapter(hook_spool)
        self._hooks_initialized = False
        self.adapters = adapters or [
            CodexAdapter(sources, int(config.get("max_sessions", 6)) * 3),
            ClaudeAdapter(sources),
            PaseoAdapter(sources),
        ]
        self.usage_provider = usage_provider or UnavailableCodexUsageProvider()
        self.daily_tokens = CodexDailyTokenTracker(sources)
        self.events = deque(maxlen=10)
        self._last_event_key: Dict[str, tuple[str | None, str | None]] = {}
        self._pending_events: List[SessionObservation] = []
        self.revision_path = os.path.expanduser(str(config.get("state_file") or os.path.join(os.path.dirname(hook_spool), f"{self.host_id}-state.json")))
        self.revision = self._load_revision()
        self.last_snapshot = {
            "schema": 2, "revision": self.revision, "host_id": self.host_id,
            "generated_at": now_iso(), "sessions": [],
            "usage": {"codex": {"state": "unavailable"}},
        }
        self.last_debug_snapshot: Dict[str, Any] = {"sessions": []}
        self.last_mqtt_snapshot: Dict[str, Any] | None = None
        self.last_heartbeat = 0.0
        self.started_at = time.monotonic()
        self.lock = RLock()

    def consume_hooks(self):
        observations = self.hooks.poll()
        initial = not self._hooks_initialized
        self._hooks_initialized = True
        if initial:
            latest: Dict[str, SessionObservation] = {}
            for observation in observations:
                latest[f"{observation.provider}:{observation.session_id}"] = observation
            observations = list(latest.values())
        for observation in observations:
            key = (observation.status, observation.activity)
            event_key = f"{observation.provider}:{observation.session_id}"
            if self._last_event_key.get(event_key) == key:
                continue
            self._last_event_key[event_key] = key
            if len(self._last_event_key) > 2048:
                self._last_event_key.pop(next(iter(self._last_event_key)))
            self.store.apply(observation)
            if not initial:
                self._pending_events.append(observation)
            with self.lock:
                self.events.append({
                    "id": observation.session_id,
                    "provider": observation.provider,
                    "session_id": observation.session_id,
                    "status": observation.status,
                    "observed_at": observation.observed_at,
                })

    def _load_revision(self) -> int:
        try:
            with open(self.revision_path, encoding="utf-8") as handle:
                value = json.load(handle)
            if value.get("host_id") == self.host_id:
                return max(0, int(value.get("revision", 0)))
        except (OSError, ValueError, TypeError, json.JSONDecodeError):
            pass
        return 0

    def _save_revision(self) -> None:
        if getattr(self.publisher, "dry_run", False):
            return
        parent = os.path.dirname(self.revision_path)
        if parent:
            os.makedirs(parent, mode=0o700, exist_ok=True)
        fd, temporary = tempfile.mkstemp(prefix=".vibeye-state-", dir=parent or ".")
        try:
            with os.fdopen(fd, "w", encoding="utf-8") as handle:
                json.dump({"schema": 2, "host_id": self.host_id, "revision": self.revision}, handle)
                handle.flush(); os.fsync(handle.fileno())
            os.chmod(temporary, stat.S_IRUSR | stat.S_IWUSR)
            os.replace(temporary, self.revision_path)
        except BaseException:
            try: os.unlink(temporary)
            except FileNotFoundError: pass
            raise

    def _legacy_observations(self) -> List[SessionObservation]:
        """Compatibility bridge for callers with only the old source shape."""
        sources = self.config.get("sources", {})
        if any(sources.get(key) for key in (
            "codex_index", "codex_sessions_dir", "codex_sessions_glob",
            "codex_archived_sessions_dir", "claude_sessions_glob", "paseo_agents_glob",
        )):
            return []
        result = []
        for session in collect_files(self.config):
            result.append(SessionObservation(
                provider=session.source, session_id=session.id,
                observed_at=session.updated_at or now_iso(), source_kind="adapter",
                status=session.status, activity=session.status, title=session.title,
                project=session.cwd, token_metrics=session.metrics, stale=False,
            ))
        return result

    def _poll_adapters(self) -> None:
        observations: List[SessionObservation] = []
        for adapter in self.adapters:
            observations.extend(adapter.poll())
        observations.extend(self._legacy_observations())
        self.store.apply_all(observations)
        self.store.prune(int(self.config.get("retention_hours", 24)))

    def _usage(self) -> Dict[str, Any]:
        try:
            usage = self.usage_provider.get_usage()
            if not isinstance(usage, dict) or usage.get("state") not in {"available", "unavailable", "stale"}:
                raise ValueError("invalid usage state")
            codex = dict(usage)
        except Exception:
            codex = {"state": "unavailable"}
        try:
            daily = self.daily_tokens.get_daily()
            if daily is not None:
                codex["daily"] = daily
        except Exception:
            pass
        return {"codex": codex}

    def _full_sessions(self) -> List[Dict[str, Any]]:
        return self.reducer.reduce(self.store.sessions())

    def snapshot(self, revision: int | None = None) -> Dict[str, Any]:
        generated_at = now_iso()
        sessions = self._full_sessions()
        self.last_debug_snapshot = {
            "schema": 2,
            "host_id": self.host_id,
            "generated_at": generated_at,
            "sessions": sessions,
        }
        return self.projector.snapshot(
            self.revision if revision is None else revision,
            generated_at,
            sessions,
            self._usage(),
        )

    @staticmethod
    def _content(payload: Dict[str, Any]) -> Dict[str, Any]:
        copy = dict(payload)
        copy.pop("revision", None)
        copy.pop("generated_at", None)
        return copy

    def _publish_events(self) -> None:
        for observation in self._pending_events:
            if observation.status == "unknown":
                continue
            public = self.projector.session({
                "id": observation.session_id,
                "provider": observation.provider,
                "status": observation.status,
                "observed_at": observation.observed_at,
            })
            self.revision += 1
            self._save_revision()
            self.publisher.publish("event", {
                "schema": 2,
                "event_id": str(uuid.uuid4()),
                "revision": self.revision,
                "session_id": public["id"],
                "status": observation.status,
                "occurred_at": observation.observed_at,
            })
        self._pending_events.clear()

    def _heartbeat(self, force: bool = False) -> None:
        current = time.monotonic()
        interval = float(self.config.get("heartbeat_interval_s", 15))
        if force or current - self.last_heartbeat >= interval:
            self.publisher.publish("heartbeat", {
                "schema": 2,
                "host_id": self.host_id,
                "revision": self.revision,
                "sent_at": now_iso(),
            })
            self.last_heartbeat = current

    def diagnostics(self) -> Dict[str, Any]:
        adapter_data = {}
        for adapter in self.adapters:
            name = adapter.__class__.__name__
            if hasattr(adapter, "diagnostics"):
                adapter_data[name] = adapter.diagnostics()
            elif hasattr(adapter, "bad_files"):
                adapter_data[name] = {"bad_files": adapter.bad_files}
        return {
            "schema": 2,
            "host_id": self.host_id,
            "revision": self.revision,
            "uptime_s": round(time.monotonic() - self.started_at, 3),
            "hook_reader": vars(self.hooks.reader.diagnostics),
            "adapters": adapter_data,
            "session_count": len(self.store.sessions()),
        }

    def debug_state(self):
        with self.lock:
            return {
                "snapshot": self.last_debug_snapshot,
                "mqtt_snapshot": self.last_snapshot,
                "events": list(self.events),
                "diagnostics": self.diagnostics(),
            }

    def run_once(self):
        self.consume_hooks()
        self._poll_adapters()
        candidate = self.snapshot(self.revision + 1)
        if self.last_mqtt_snapshot is None or self._content(candidate) != self._content(self.last_mqtt_snapshot):
            self.revision += 1
            self._save_revision()
            candidate["revision"] = self.revision
            with self.lock:
                self.last_snapshot = candidate
            self.publisher.publish("snapshot", candidate, retain=True)
            self.last_mqtt_snapshot = candidate
        self._publish_events()
        self._heartbeat(force=self.last_heartbeat == 0)

    def run(self, once=False):
        while True:
            self.run_once()
            if once:
                return
            time.sleep(float(self.config.get("poll_interval_s", 2)))
