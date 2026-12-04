from dataclasses import dataclass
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
