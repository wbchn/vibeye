from dataclasses import dataclass, asdict, field
from datetime import datetime, timezone
from typing import Optional, Dict, Any

STATUSES = {"working", "waiting_user", "waiting_permission", "completed", "failed", "idle", "unknown"}

def now_iso():
    return datetime.now(timezone.utc).isoformat().replace("+00:00", "Z")

def parse_time(value):
    if not value:
        return None
    try:
        return datetime.fromisoformat(str(value).replace("Z", "+00:00"))
    except (TypeError, ValueError):
        return None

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
        d["age_s"] = max(0, int((datetime.now(timezone.utc) - (parse_time(self.updated_at) or datetime.now(timezone.utc)).astimezone(timezone.utc)).total_seconds()))
        d.pop("status_at", None)
        if not d.get("metrics"):
            d.pop("metrics")
        return d
