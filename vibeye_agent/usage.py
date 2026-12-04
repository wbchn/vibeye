"""Quota providers and local token summaries."""
from __future__ import annotations

import os
from dataclasses import dataclass, field
from datetime import date, datetime, tzinfo
from typing import Any, Dict, Optional, Protocol

from .adapters import IncrementalJsonlReader
from .model import parse_time
from .sources import _jsonl_paths


class CodexUsageProvider(Protocol):
    def get_usage(self) -> Dict[str, Any]: ...


class UnavailableCodexUsageProvider:
    def get_usage(self) -> Dict[str, Any]:
        return {"state": "unavailable"}


@dataclass
class _DailyFileState:
    reader: IncrementalJsonlReader = field(default_factory=IncrementalJsonlReader)
    session_id: str = ""
    day: Optional[date] = None
    tokens: int = 0
    has_tokens: bool = False
    last_total: Optional[int] = None

    def start_day(self, day: date, reset_counter: bool = False) -> None:
        self.day = day
        self.tokens = 0
        self.has_tokens = False
        if reset_counter:
            self.session_id = ""
            self.last_total = None


class CodexDailyTokenTracker:
    """Incrementally aggregate Codex cumulative token counters by local day."""

    def __init__(self, sources: Dict[str, Any], local_timezone: tzinfo | None = None) -> None:
        self.sources = sources
        self.local_timezone = local_timezone or datetime.now().astimezone().tzinfo
        self.files: Dict[str, _DailyFileState] = {}

    def _paths(self, day: date) -> list[str]:
        paths: list[str] = []
        for key in ("codex_sessions_dir", "codex_sessions_glob", "codex_archived_sessions_dir"):
            paths.extend(_jsonl_paths(self.sources.get(key, "")))
        result = []
        for path in dict.fromkeys(os.path.abspath(item) for item in paths):
            try:
                modified = datetime.fromtimestamp(os.path.getmtime(path), self.local_timezone).date()
            except OSError:
                continue
            if modified >= day:
                result.append(path)
        return result

    def _consume(self, state: _DailyFileState, rows: list[Dict[str, Any]], day: date) -> None:
        for row in rows:
            payload = row.get("payload") if isinstance(row.get("payload"), dict) else {}
            if row.get("type") == "session_meta":
                state.session_id = str(payload.get("session_id") or payload.get("id") or state.session_id)
            info = payload.get("info") if isinstance(payload.get("info"), dict) else {}
            total_usage = info.get("total_token_usage") if isinstance(info.get("total_token_usage"), dict) else {}
            total = total_usage.get("total_tokens")
            if not isinstance(total, int) or isinstance(total, bool) or total < 0:
                continue
            stamp = parse_time(str(row.get("timestamp") or row.get("observed_at") or ""))
            if stamp is None:
                continue
            row_day = stamp.astimezone(self.local_timezone).date()
            if row_day < day:
                state.last_total = total
                continue
            if row_day > day:
                continue
            if state.last_total is None or total < state.last_total:
                state.tokens += total
            else:
                state.tokens += total - state.last_total
            state.last_total = total
            state.has_tokens = True

    def get_daily(self, now: datetime | None = None) -> Optional[Dict[str, Any]]:
        current = now or datetime.now().astimezone()
        if current.tzinfo is None:
            current = current.replace(tzinfo=self.local_timezone)
        else:
            current = current.astimezone(self.local_timezone)
        day = current.date()
        active_paths = set(self._paths(day))
        for path in active_paths:
            state = self.files.setdefault(path, _DailyFileState())
            if state.day != day:
                state.start_day(day)
            generation = (state.reader.diagnostics.rotations, state.reader.diagnostics.truncations)
            rows = state.reader.read(path)
            if generation != (state.reader.diagnostics.rotations, state.reader.diagnostics.truncations):
                state.start_day(day, reset_counter=True)
            self._consume(state, rows, day)
        for path in list(self.files):
            if path not in active_paths:
                self.files.pop(path, None)

        by_session: Dict[str, int] = {}
        for path, state in self.files.items():
            if state.day != day or not state.has_tokens:
                continue
            key = state.session_id or path
            by_session[key] = max(by_session.get(key, 0), state.tokens)
        if not by_session:
            return None
        return {"date": day.isoformat(), "tokens": sum(by_session.values())}
