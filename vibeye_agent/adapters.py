"""Version-isolated provider adapters and incremental JSONL readers."""
from __future__ import annotations

import glob
import json
import os
from dataclasses import dataclass, field
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Dict, Iterable, List, Optional

from .model import SessionObservation, now_iso
from .normalize import classify
from .sources import _is_internal_user_context, _jsonl_paths, _session_metrics, _usage, _user_visible_text


def _row_time(row: Dict[str, Any], default_now: bool = True) -> str:
    value = row.get("timestamp") or row.get("observed_at")
    if value:
        return str(value)
    received = row.get("received_at")
    if isinstance(received, (int, float)):
        return datetime.fromtimestamp(received, timezone.utc).isoformat().replace("+00:00", "Z")
    return now_iso() if default_now else ""


@dataclass
class ReaderDiagnostics:
    lines: int = 0
    bad_lines: int = 0
    rotations: int = 0
    truncations: int = 0
    read_errors: int = 0


class IncrementalJsonlReader:
    """Read appended complete lines and recover from replacement/truncation."""

    def __init__(self) -> None:
        self.path: Optional[str] = None
        self.offset = 0
        self.identity: Optional[tuple[int, int]] = None
        self.mtime_ns: Optional[int] = None
        self.partial = b""
        self.diagnostics = ReaderDiagnostics()

    def read(self, path: str) -> List[Dict[str, Any]]:
        expanded = os.path.expanduser(path)
        try:
            stat = os.stat(expanded)
        except OSError:
            return []
        identity = (stat.st_dev, stat.st_ino)
        if self.path != expanded:
            self.path, self.offset, self.identity, self.partial = expanded, 0, identity, b""
        elif self.identity != identity:
            self.diagnostics.rotations += 1
            self.offset, self.identity, self.partial = 0, identity, b""
        elif stat.st_size < self.offset:
            self.diagnostics.truncations += 1
            self.offset, self.partial = 0, b""
        elif stat.st_size == self.offset and self.mtime_ns is not None and stat.st_mtime_ns != self.mtime_ns:
            self.diagnostics.truncations += 1
            self.offset, self.partial = 0, b""
        self.mtime_ns = stat.st_mtime_ns
        try:
            with open(expanded, "rb") as handle:
                handle.seek(self.offset)
                chunk = handle.read()
                self.offset = handle.tell()
        except OSError:
            self.diagnostics.read_errors += 1
            return []
        data = self.partial + chunk
        lines = data.split(b"\n")
        self.partial = lines.pop() if lines else b""
        result = []
        for raw in lines:
            if not raw.strip():
                continue
            self.diagnostics.lines += 1
            try:
                value = json.loads(raw.decode("utf-8", "replace"))
                if isinstance(value, dict):
                    result.append(value)
                else:
                    self.diagnostics.bad_lines += 1
            except (UnicodeDecodeError, json.JSONDecodeError):
                self.diagnostics.bad_lines += 1
        return result


@dataclass
class _FileState:
    provider: str
    path: str
    reader: IncrementalJsonlReader = field(default_factory=IncrementalJsonlReader)
    session_id: str = ""
    observed_at: str = ""
    status: str = "idle"
    activity: str = "idle"
    title: str = ""
    project: str = ""
    metrics: Dict[str, Any] = field(default_factory=dict)
    title_seen: bool = False
    stale_emitted: bool = False

    def reset_content(self) -> None:
        self.session_id = ""
        self.observed_at = ""
        self.status = "idle"
        self.activity = "idle"
        self.title = ""
        self.project = ""
        self.metrics.clear()
        self.title_seen = False
        self.stale_emitted = False

    def consume(self, rows: List[Dict[str, Any]]) -> Optional[SessionObservation]:
        if not rows:
            return None
        self.stale_emitted = False
        for row in rows:
            payload = row.get("payload") if isinstance(row.get("payload"), dict) else {}
            row_stamp = _row_time(row, default_now=False)
            if row_stamp:
                self.observed_at = row_stamp
            if row.get("type") == "session_meta":
                self.session_id = str(payload.get("session_id") or payload.get("id") or self.session_id)
                self.project = str(payload.get("cwd") or self.project)
            elif row.get("type") == "turn_context":
                self.project = str(payload.get("cwd") or self.project)
            if row.get("type") == "response_item" and payload.get("role") == "user" and not self.title_seen:
                content = payload.get("content") if isinstance(payload.get("content"), list) else []
                text = " ".join(
                    item.get("text", "") for item in content
                    if isinstance(item, dict) and isinstance(item.get("text"), str)
                ).strip()
                if text and not _is_internal_user_context(text):
                    self.title = _user_visible_text(text).splitlines()[0]
                    self.title_seen = True
            status = classify(payload or row, "unknown")
            if status != "unknown":
                self.status = status
                self.activity = status
            parsed = _session_metrics([row])
            if parsed:
                self.metrics.update(parsed)
        if not self.observed_at:
            try:
                self.observed_at = datetime.fromtimestamp(os.path.getmtime(self.path), timezone.utc).isoformat().replace("+00:00", "Z")
            except OSError:
                self.observed_at = now_iso()
        if not self.session_id:
            self.session_id = Path(self.path).stem
        return SessionObservation(
            provider=self.provider,
            session_id=self.session_id,
            observed_at=self.observed_at or now_iso(),
            source_kind="rollout",
            status=self.status,
            activity=self.activity,
            title=self.title,
            project=self.project,
            token_metrics=dict(self.metrics),
            stale=False,
        )

    def stale_observation(self) -> Optional[SessionObservation]:
        if not self.session_id or self.stale_emitted:
            return None
        self.stale_emitted = True
        return SessionObservation(
            provider=self.provider,
            session_id=self.session_id,
            observed_at=now_iso(),
            source_kind="adapter",
            stale=True,
        )


class CodexAdapter:
    def __init__(self, sources: Dict[str, Any], candidate_limit: int = 18) -> None:
        self.sources = sources
        self.candidate_limit = candidate_limit
        self.files: Dict[str, _FileState] = {}
        self.index_reader = IncrementalJsonlReader()

    def _paths(self) -> List[str]:
        paths: List[str] = []
        for key in ("codex_sessions_dir", "codex_sessions_glob", "codex_archived_sessions_dir"):
            paths.extend(_jsonl_paths(self.sources.get(key, "")))
        paths = list(dict.fromkeys(paths))
        paths.sort(key=lambda item: os.path.getmtime(item) if os.path.exists(item) else 0, reverse=True)
        return paths[: self.candidate_limit]

    def poll(self) -> List[SessionObservation]:
        observations: List[SessionObservation] = []
        index = self.sources.get("codex_index")
        if index:
            for row in self.index_reader.read(str(index)):
                sid = str(row.get("id") or row.get("session_id") or "")
                if sid:
                    observations.append(SessionObservation(
                        "codex", sid, str(row.get("updated_at") or now_iso()), "index",
                        title=str(row.get("thread_name") or ""),
                    ))
        active_paths = self._paths()
        for path in active_paths:
            state = self.files.setdefault(path, _FileState("codex", path))
            errors = state.reader.diagnostics.read_errors
            generation = (state.reader.diagnostics.rotations, state.reader.diagnostics.truncations)
            rows = state.reader.read(path)
            if generation != (state.reader.diagnostics.rotations, state.reader.diagnostics.truncations):
                state.reset_content()
            observation = state.consume(rows)
            if observation:
                observations.append(observation)
            elif state.reader.diagnostics.read_errors > errors:
                stale = state.stale_observation()
                if stale:
                    observations.append(stale)
        for path, state in self.files.items():
            if not os.path.exists(path):
                stale = state.stale_observation()
                if stale:
                    observations.append(stale)
        if len(self.files) > self.candidate_limit * 2:
            inactive = [path for path in self.files if path not in active_paths]
            inactive.sort(key=lambda item: os.path.getmtime(item) if os.path.exists(item) else 0)
            for path in inactive[: len(self.files) - self.candidate_limit * 2]:
                self.files.pop(path, None)
        return observations

    def diagnostics(self) -> Dict[str, Any]:
        readers = [state.reader.diagnostics for state in self.files.values()] + [self.index_reader.diagnostics]
        return {
            "files": len(self.files),
            "lines": sum(item.lines for item in readers),
            "bad_lines": sum(item.bad_lines for item in readers),
            "rotations": sum(item.rotations for item in readers),
            "truncations": sum(item.truncations for item in readers),
            "read_errors": sum(item.read_errors for item in readers),
        }


class ClaudeAdapter:
    def __init__(self, sources: Dict[str, Any]) -> None:
        self.pattern = os.path.expanduser(str(sources.get("claude_sessions_glob", "")))
        self.files: Dict[str, _FileState] = {}

    def poll(self) -> List[SessionObservation]:
        result = []
        for path in glob.glob(self.pattern):
            state = self.files.setdefault(path, _FileState("claude", path))
            errors = state.reader.diagnostics.read_errors
            generation = (state.reader.diagnostics.rotations, state.reader.diagnostics.truncations)
            rows = state.reader.read(path)
            if generation != (state.reader.diagnostics.rotations, state.reader.diagnostics.truncations):
                state.reset_content()
            observation = state.consume(rows)
            if observation:
                result.append(observation)
            elif state.reader.diagnostics.read_errors > errors:
                stale = state.stale_observation()
                if stale:
                    result.append(stale)
        for path, state in self.files.items():
            if not os.path.exists(path):
                stale = state.stale_observation()
                if stale:
                    result.append(stale)
        return result


class PaseoAdapter:
    def __init__(self, sources: Dict[str, Any]) -> None:
        self.pattern = os.path.expanduser(str(sources.get("paseo_agents_glob", "")))
        self.mtimes: Dict[str, int] = {}
        self.bad_files = 0

    def poll(self) -> List[SessionObservation]:
        result = []
        for path in glob.glob(self.pattern, recursive=True):
            try:
                stamp = os.stat(path).st_mtime_ns
                if self.mtimes.get(path) == stamp:
                    continue
                self.mtimes[path] = stamp
                with open(path, encoding="utf-8", errors="replace") as handle:
                    item = json.load(handle)
            except (OSError, json.JSONDecodeError):
                self.bad_files += 1
                continue
            sid = str(item.get("id") or "")
            if not sid:
                continue
            attention = str(item.get("attentionReason") or "")
            status = classify({"status": item.get("lastStatus"), "detail": attention}, "idle")
            if item.get("requiresAttention") and status not in {"waiting_user", "waiting_permission"}:
                status = "waiting_user"
            result.append(SessionObservation(
                provider=str(item.get("provider") or "paseo").lower(),
                session_id="paseo:" + sid,
                observed_at=str(item.get("lastActivityAt") or item.get("updatedAt") or item.get("createdAt") or now_iso()),
                source_kind="adapter",
                status=status,
                activity=status,
                title=str(item.get("title") or ""),
                project=str(item.get("cwd") or ""),
                stale=False,
            ))
        return result


class HookAdapter:
    def __init__(self, path: str) -> None:
        self.path = os.path.expanduser(path)
        self.reader = IncrementalJsonlReader()

    def poll(self) -> List[SessionObservation]:
        result = []
        for event in self.reader.read(self.path):
            payload = event.get("payload") if isinstance(event.get("payload"), dict) else event
            sid = str(payload.get("session_id") or payload.get("id") or event.get("session_id") or "")
            if not sid:
                continue
            provider = str(event.get("source") or payload.get("source") or "codex")
            status = classify(payload)
            result.append(SessionObservation(
                provider=provider,
                session_id=sid,
                observed_at=_row_time(event),
                source_kind="hook",
                status=status,
                activity=status,
                stale=False,
            ))
        return result
