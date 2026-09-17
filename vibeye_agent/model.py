from dataclasses import dataclass, asdict, field
from datetime import datetime, timezone
from typing import Optional, Dict, Any

STATUSES = {"working", "waiting_user", "waiting_permission", "completed", "failed", "idle", "unknown"}
ATTENTION_STATUSES = {"waiting_user", "waiting_permission", "failed"}

def now_iso():
    return datetime.now(timezone.utc).isoformat().replace("+00:00", "Z")

def parse_time(value):
    if not value:
        return None
    try:
        return datetime.fromisoformat(str(value).replace("Z", "+00:00"))
    except (TypeError, ValueError):
        return None


def local_time(value: str) -> str:
    """Format an ISO timestamp in the monitor host's local timezone."""
    stamp = parse_time(value)
    if stamp is None:
        return ""
    return stamp.astimezone().strftime("%Y-%m-%d %H:%M")

@dataclass
class Session:
    id: str
    source: str
    title: str = ""
    cwd: str = ""
    status: str = "unknown"
    updated_at: str = ""
    detail: str = ""
    status_at: str = ""
    metrics: Dict[str, Any] = field(default_factory=dict)
    token_count: Optional[int] = None
    ttft_ms: Optional[int] = None

    def normalized(self):
        if self.status not in STATUSES:
            self.status = "unknown"
        return self

    def public(self) -> Dict[str, Any]:
        d = asdict(self)
        d["updated_local"] = local_time(self.updated_at)
        d.pop("status_at", None)
        if not d.get("metrics"):
            d.pop("metrics")
        return d


@dataclass(frozen=True)
class SessionObservation:
    """Provider-neutral partial observation.

    Adapters may leave fields as ``None``.  ObservationStore merges each field
    independently by ``observed_at``; a hook wins when timestamps tie.
    """

    provider: str
    session_id: str
    observed_at: str
    source_kind: str
    status: Optional[str] = None
    activity: Optional[str] = None
    title: Optional[str] = None
    project: Optional[str] = None
    token_metrics: Optional[Dict[str, Any]] = None
    stale: Optional[bool] = None

    def normalized_status(self) -> Optional[str]:
        if self.status is None:
            return None
        return self.status if self.status in STATUSES else "unknown"
