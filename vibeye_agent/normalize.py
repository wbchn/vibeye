import re
from typing import Any, Dict, Optional
from .model import local_time, now_iso

PERMISSION_RE = re.compile(r"permission|approval|authorize|授权|确认|批准", re.I)
USER_RE = re.compile(r"user.?input|input.?required|ask.?user|user.?prompt|prompt.?submit|等待.*输入|需要.*输入", re.I)
FAIL_RE = re.compile(r"fail|error|异常|失败", re.I)
DONE_RE = re.compile(r"complete|finish|stop|done|success|完成|结束", re.I)
WORK_RE = re.compile(r"start|tool|command|exec|reason|work|处理中|运行", re.I)

def classify(event: Dict[str, Any], fallback: str = "unknown") -> str:
    explicit = str(event.get("status", ""))
    aliases = {"needs_user": "waiting_user", "user_input": "waiting_user", "permission": "waiting_permission", "approval": "waiting_permission", "running": "working", "success": "completed", "error": "failed"}
    if explicit in aliases: return aliases[explicit]
    if explicit in {"working", "waiting_user", "waiting_permission", "completed", "failed", "idle", "unknown"}: return explicit
    event_name = str(event.get("hook_event_name") or event.get("hookEventName") or event.get("event") or event.get("type") or "")
    hook_status = {
        "UserPromptSubmit": "waiting_user",
        "PermissionRequest": "waiting_permission",
        "PreToolUse": "working",
        "PostToolUse": "working",
        "SessionStart": "working",
        "SubagentStart": "working",
        "Stop": "completed",
        "SubagentStop": "completed",
        "SessionEnd": "completed",
        "Interrupt": "completed",
    }.get(event_name)
    if hook_status:
        return hook_status
    text = " ".join(str(event.get(k, "")) for k in ("type", "event", "hook_event_name", "hookEventName", "detail", "message", "notification_type", "reason", "tool_name"))
    if PERMISSION_RE.search(text): return "waiting_permission"
    if USER_RE.search(text): return "waiting_user"
    if FAIL_RE.search(text): return "failed"
    if DONE_RE.search(text): return "completed"
    if WORK_RE.search(text): return "working"
    return fallback

def event_to_patch(event: Dict[str, Any]) -> Dict[str, Any]:
    p = event.get("payload") if isinstance(event.get("payload"), dict) else event
    updated_at = p.get("timestamp") or event.get("timestamp") or now_iso()
    return {
        "id": p.get("session_id") or p.get("id") or event.get("session_id") or event.get("id", ""),
        "status": classify(p),
        "detail": str(p.get("detail") or p.get("message") or p.get("type") or ""),
        "updated_at": updated_at,
        "updated_local": local_time(updated_at),
        "status_at": now_iso(),
    }
