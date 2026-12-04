"""Projection from full local state to the bounded, privacy-safe MQTT DTO."""
from __future__ import annotations

import hashlib
import json
import os
import re
from typing import Any, Dict, Iterable

from .model import ATTENTION_STATUSES


MAX_SNAPSHOT_BYTES = 8 * 1024
_SPACE_RE = re.compile(r"\s+")
_SECRET_RE = re.compile(r"(?i)(?:bearer\s+\S+|sk-[A-Za-z0-9_-]{8,}|(?:/Users|/home)/[^\s]+)")
_ACTIVITY = {
    "working": "working",
    "waiting_user": "waiting for input",
    "waiting_permission": "waiting for permission",
    "completed": "completed",
    "failed": "failed",
    "idle": "idle",
    "unknown": "unknown",
}


def truncate_codepoints(value: Any, limit: int) -> str:
    text = _SECRET_RE.sub("[redacted]", str(value or ""))
    text = _SPACE_RE.sub(" ", text).strip()
    return text if len(text) <= limit else text[: max(0, limit - 1)] + "…"


class PrivacyProjector:
    def __init__(self, host_id: str, max_bytes: int = MAX_SNAPSHOT_BYTES) -> None:
        self.host_id = host_id
        self.max_bytes = max_bytes

    def _opaque_id(self, provider: str, session_id: str) -> str:
        value = f"{self.host_id}\0{provider}\0{session_id}".encode("utf-8", "replace")
        return hashlib.sha256(value).hexdigest()[:20]

    def session(self, item: Dict[str, Any]) -> Dict[str, Any]:
        provider = truncate_codepoints(item.get("provider"), 16) or "unknown"
        status = str(item.get("status") or "unknown")
        metrics = item.get("token_metrics") if isinstance(item.get("token_metrics"), dict) else {}
        usage = metrics.get("usage") if isinstance(metrics.get("usage"), dict) else metrics
        total = usage.get("total_tokens") if isinstance(usage, dict) else None
        window = metrics.get("context_window")
        last_usage = metrics.get("last_usage") if isinstance(metrics.get("last_usage"), dict) else {}
        context_tokens = last_usage.get("total_tokens") if isinstance(last_usage, dict) else None
        ttft_ms = metrics.get("ttft_ms")
        public_metrics: Dict[str, Any] = {}
        if isinstance(total, int) and not isinstance(total, bool) and total >= 0:
            public_metrics["tokens"] = total
        if isinstance(window, int) and window > 0 and isinstance(context_tokens, int):
            public_metrics["context_pct"] = min(100, max(0, round(context_tokens * 100 / window)))
        if isinstance(ttft_ms, int) and not isinstance(ttft_ms, bool) and ttft_ms >= 0:
            public_metrics["ttft_ms"] = ttft_ms
        return {
            "id": self._opaque_id(provider, str(item.get("id", ""))),
            "provider": provider,
            "status": status,
            "attention": status in ATTENTION_STATUSES,
            "stale": bool(item.get("stale", False)),
            "display_title": truncate_codepoints(item.get("title") or item.get("id"), 48),
            "project": truncate_codepoints(os.path.basename(str(item.get("project") or "")), 24),
            "activity": _ACTIVITY.get(status, "unknown"),
            "observed_at": str(item.get("observed_at") or ""),
            "metrics": public_metrics,
        }

    @staticmethod
    def _encoded(payload: Dict[str, Any]) -> bytes:
        return json.dumps(payload, ensure_ascii=False, separators=(",", ":")).encode("utf-8")

    def snapshot(self, revision: int, generated_at: str, sessions: Iterable[Dict[str, Any]],
                 usage: Dict[str, Any]) -> Dict[str, Any]:
        payload = {
            "schema": 2,
            "revision": revision,
            "host_id": self.host_id,
            "generated_at": generated_at,
            "sessions": [self.session(item) for item in sessions],
            "usage": usage,
        }
        if len(self._encoded(payload)) <= self.max_bytes:
            return payload
        for session in payload["sessions"]:
            session.pop("metrics", None)
        if len(self._encoded(payload)) <= self.max_bytes:
            return payload
        for limit in (32, 20, 12):
            for session in payload["sessions"]:
                session["display_title"] = truncate_codepoints(session["display_title"], limit)
            if len(self._encoded(payload)) <= self.max_bytes:
                return payload
        for session in payload["sessions"]:
            session.pop("project", None)
            session.pop("activity", None)
        while payload["sessions"] and len(self._encoded(payload)) > self.max_bytes:
            payload["sessions"].pop()
        if len(self._encoded(payload)) > self.max_bytes:
            payload["usage"] = {"codex": {"state": "unavailable"}}
        if len(self._encoded(payload)) > self.max_bytes:
            raise ValueError("snapshot envelope exceeds configured payload limit")
        return payload
