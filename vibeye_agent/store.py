"""Field-level observation merge and canonical state reduction."""
from __future__ import annotations

from dataclasses import dataclass, field
from datetime import datetime, timedelta, timezone
from typing import Any, Dict, Iterable, List, Tuple

from .model import SessionObservation, now_iso, parse_time


_SOURCE_PRIORITY = {"hook": 3, "rollout": 2, "index": 1, "adapter": 1}
_STATUS_PRIORITY = {
    "waiting_permission": 0,
    "waiting_user": 1,
    "failed": 2,
    "working": 3,
    "completed": 4,
    "idle": 5,
    "unknown": 6,
}


def _stamp(value: str) -> datetime:
    return parse_time(value) or datetime.min.replace(tzinfo=timezone.utc)


@dataclass
class _Record:
    provider: str
    session_id: str
    fields: Dict[str, Tuple[Any, str, int]] = field(default_factory=dict)


class ObservationStore:
    def __init__(self) -> None:
        self._records: Dict[Tuple[str, str], _Record] = {}

    def apply(self, observation: SessionObservation) -> bool:
        if not observation.session_id:
            return False
        key = (observation.provider, observation.session_id)
        record = self._records.setdefault(key, _Record(*key))
        changed = False
        priority = _SOURCE_PRIORITY.get(observation.source_kind, 0)
        values = {
            "status": observation.normalized_status(),
            "activity": observation.activity,
            "title": observation.title,
            "project": observation.project,
            "token_metrics": observation.token_metrics,
            "stale": observation.stale,
        }
        for name, value in values.items():
            if value is None:
                continue
            if name in {"activity", "title", "project"} and value == "":
                continue
            if name == "token_metrics" and value == {}:
                continue
            current = record.fields.get(name)
            if current is None or (_stamp(observation.observed_at), priority) >= (_stamp(current[1]), current[2]):
                replacement = (value, observation.observed_at, priority)
                if replacement != current:
                    record.fields[name] = replacement
                    changed = True
        return changed

    def apply_all(self, observations: Iterable[SessionObservation]) -> bool:
        changed = False
        for item in observations:
            changed = self.apply(item) or changed
        return changed

    def sessions(self) -> List[Dict[str, Any]]:
        result = []
        for record in self._records.values():
            fields = record.fields
            observed_at = max((item[1] for item in fields.values()), default=now_iso(), key=_stamp)
            result.append({
                "id": record.session_id,
                "provider": record.provider,
                "status": fields.get("status", ("unknown", "", 0))[0],
                "activity": fields.get("activity", ("", "", 0))[0],
                "title": fields.get("title", ("", "", 0))[0],
                "project": fields.get("project", ("", "", 0))[0],
                "token_metrics": fields.get("token_metrics", ({}, "", 0))[0],
                "stale": fields.get("stale", (False, "", 0))[0],
                "observed_at": observed_at,
                "field_observed_at": {name: value[1] for name, value in fields.items()},
            })
        return result

    def prune(self, retention_hours: int, now: datetime | None = None) -> int:
        cutoff = (now or datetime.now(timezone.utc)) - timedelta(hours=max(1, retention_hours))
        remove = []
        for key, record in self._records.items():
            latest = max((_stamp(item[1]) for item in record.fields.values()), default=_stamp(""))
            if latest != _stamp("") and latest < cutoff:
                remove.append(key)
        for key in remove:
            del self._records[key]
        return len(remove)


class StateReducer:
    def __init__(self, max_sessions: int = 6, retention_hours: int = 24) -> None:
        self.max_sessions = max(1, min(int(max_sessions), 6))
        self.retention = timedelta(hours=max(1, int(retention_hours)))

    def reduce(self, sessions: Iterable[Dict[str, Any]], now: datetime | None = None) -> List[Dict[str, Any]]:
        current = now or datetime.now(timezone.utc)
        cutoff = current - self.retention
        fresh = []
        for session in sessions:
            observed = _stamp(str(session.get("observed_at", "")))
            if observed != datetime.min.replace(tzinfo=timezone.utc) and observed < cutoff:
                continue
            fresh.append(dict(session))
        fresh.sort(key=lambda item: _stamp(str(item.get("observed_at", ""))), reverse=True)
        fresh.sort(key=lambda item: _STATUS_PRIORITY.get(str(item.get("status")), 6))
        return fresh[: self.max_sessions]
