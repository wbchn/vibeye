import glob, json, os
import re
from typing import Any, Dict, List, Optional
from .model import Session, now_iso
from .normalize import event_to_patch

def _read_jsonl(path, limit=5000):
    try:
        with open(os.path.expanduser(path), encoding="utf-8", errors="replace") as f:
            lines = f.readlines()[-limit:]
    except (OSError, IOError): return []
    out = []
    for line in lines:
        try: out.append(json.loads(line))
        except ValueError: continue
    return out


def _jsonl_paths(value):
    """Expand a session directory, file, or glob recursively."""
    if not value:
        return []
    path = os.path.expanduser(str(value))
    if os.path.isfile(path):
        return [path]
    if os.path.isdir(path):
        path = os.path.join(path, "**", "*.jsonl")
    return glob.glob(path, recursive=True)

_USAGE_FIELDS = ("input_tokens", "cached_input_tokens", "cache_write_input_tokens", "output_tokens", "reasoning_output_tokens", "total_tokens")


def _number(value: Any) -> Optional[int]:
    return value if isinstance(value, int) and not isinstance(value, bool) else None


def _usage(value: Any) -> Dict[str, int]:
    if not isinstance(value, dict):
        return {}
    return {key: number for key in _USAGE_FIELDS if (number := _number(value.get(key))) is not None}


def _session_metrics(rows: List[Dict[str, Any]]) -> Dict[str, Any]:
    """Read Codex's optional token_count/task_complete events.

    Hooks currently carry lifecycle data only; session JSONL is the source of
    token usage and TTFT. Missing fields are intentionally omitted so this
    remains compatible with CLI/Desktop versions that do not emit them.
    """
    metrics: Dict[str, Any] = {}
    for row in rows:
        payload = row.get("payload")
        if not isinstance(payload, dict):
            continue
        info = payload.get("info")
        if isinstance(info, dict):
            if usage := _usage(info.get("total_token_usage")):
                metrics["usage"] = usage
            if usage := _usage(info.get("last_token_usage")):
                metrics["last_usage"] = usage
            if (context_window := _number(info.get("model_context_window"))) is not None:
                metrics["context_window"] = context_window
        if (ttft_ms := _number(payload.get("time_to_first_token_ms"))) is not None:
            metrics["ttft_ms"] = ttft_ms
        if (duration_ms := _number(payload.get("duration_ms"))) is not None:
            metrics["turn_duration_ms"] = duration_ms
    return metrics


_INTERNAL_CONTEXT_TAGS = {"environment_context", "codex_apps_open_page", "external_codex_apps_open_page"}


def _user_visible_text(text: str) -> str:
    """Remove leading Codex context wrappers before extracting a user title."""
    stripped = text.lstrip()
    while stripped.startswith("<"):
        match = re.match(r"<([A-Za-z][A-Za-z0-9_-]*)>", stripped)
        if not match:
            break
        tag = match.group(1)
        if tag not in _INTERNAL_CONTEXT_TAGS and not tag.endswith("_instructions"):
            break
        closing = f"</{tag}>"
        end = stripped.find(closing, match.end())
        if end < 0:
            # A standalone injected marker can arrive without its payload.
            return ""
        stripped = stripped[end + len(closing):].lstrip()
    return stripped


def _is_internal_user_context(text: str) -> bool:
    """Identify Codex-injected context messages that are not user titles."""
    stripped = text.lstrip()
    if stripped.startswith("<recommended_plugins>"):
        return True
    visible = _user_visible_text(text)
    return not visible or visible.startswith((
        "# AGENTS.md instructions",
        "The following is the Codex agent history",
    ))


def _user_title(rows: List[Dict[str, Any]]) -> str:
    for row in rows:
        payload = row.get("payload", {})
        if row.get("type") != "response_item" or not isinstance(payload, dict) or payload.get("role") != "user":
            continue
        content = payload.get("content") or []
        text = " ".join(x.get("text", "") for x in content if isinstance(x, dict) and isinstance(x.get("text"), str)).strip()
        if text and not _is_internal_user_context(text):
            visible = _user_visible_text(text)
            if visible:
                return visible.splitlines()[0][:120]
    return ""

def _session_from_file(path, source):
    rows = _read_jsonl(path)
    if not rows: return None
    meta = next((x.get("payload", {}) for x in rows if x.get("type") == "session_meta"), {})
    sid = meta.get("session_id") or meta.get("id") or os.path.basename(path).split(".")[0]
    title, cwd, latest = _user_title(rows), meta.get("cwd", ""), ""
    state = "idle"
    detail = ""
    for row in rows:
        payload = row.get("payload", {})
        latest = row.get("timestamp") or latest
        if row.get("type") == "turn_context": cwd = payload.get("cwd") or cwd
        patch = event_to_patch(row)
        if patch["status"] != "unknown": state, detail = patch["status"], patch["detail"]
    metrics = _session_metrics(rows)
    usage = metrics.get("usage") or {}
    return Session(sid, source, title, cwd, state, latest or now_iso(), detail,
                   metrics=metrics,
                   token_count=usage.get("total_tokens"),
                   ttft_ms=metrics.get("ttft_ms")).normalized()

def _paseo_status(agent):
    attention = str(agent.get("attentionReason") or "")
    if agent.get("requiresAttention"):
        status = event_to_patch({"detail": attention})["status"]
        return (status if status != "unknown" else "waiting_user"), attention or "attention required"

    lifecycle = str(agent.get("lastStatus") or "idle").lower()
    status = {
        "running": "working",
        "working": "working",
        "waiting_user": "waiting_user",
        "waiting_permission": "waiting_permission",
        "completed": "completed",
        "failed": "failed",
        "idle": "idle",
    }.get(lifecycle, "unknown")
    return status, lifecycle

def _paseo_source(provider):
    labels = {"codex": "CDX", "claude": "CC", "opencode": "OC", "pi": "PI"}
    return "[" + labels.get(provider, provider.upper()[:4]) + "]"

def _session_from_paseo_file(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            agent = json.load(f)
    except (OSError, IOError, ValueError):
        return None

    agent_id = str(agent.get("id") or "")
    if not agent_id:
        return None
    provider = str(agent.get("provider") or "paseo").lower()
    status, detail = _paseo_status(agent)
    updated_at = agent.get("lastActivityAt") or agent.get("updatedAt") or agent.get("createdAt") or now_iso()
    return Session(
        "paseo:" + agent_id,
        _paseo_source(provider),
        str(agent.get("title") or ""),
        str(agent.get("cwd") or ""),
        status,
        str(updated_at),
        detail,
    ).normalized()

def collect_files(config) -> List[Session]:
    sources = config["sources"]
    max_sessions = int(config.get("max_sessions", 6))
    candidates = []
    index = os.path.expanduser(sources.get("codex_index", ""))
    for row in _read_jsonl(index):
        candidates.append(Session(row.get("id", ""), "codex", row.get("thread_name", ""), "", "idle", row.get("updated_at", "")))
    codex_paths = []
    for key in ("codex_sessions_dir", "codex_sessions_glob", "codex_archived_sessions_dir"):
        codex_paths.extend(_jsonl_paths(sources.get(key, "")))
    # Codex keeps hundreds of rollout files under date directories. Read only
    # the newest candidates on each poll; file mtime tracks appended rollout
    # events and avoids rereading the entire history every two seconds.
    unique_codex_paths = list(dict.fromkeys(codex_paths))
    unique_codex_paths.sort(key=lambda path: os.path.getmtime(path) if os.path.exists(path) else 0, reverse=True)
    for path in unique_codex_paths[: max_sessions * 3]:
        s = _session_from_file(path, "codex")
        if s: candidates.append(s)
    for path in glob.glob(os.path.expanduser(sources.get("claude_sessions_glob", ""))):
        s = _session_from_file(path, "claude")
        if s: candidates.append(s)
    paseo_agents_glob = os.path.expanduser(sources.get("paseo_agents_glob", ""))
    for path in glob.glob(paseo_agents_glob, recursive=True):
        s = _session_from_paseo_file(path)
        if s: candidates.append(s)
    merged = {}
    for s in candidates:
        if not s.id: continue
        if s.id not in merged or (s.updated_at or "") >= (merged[s.id].updated_at or ""):
            # A parsed session file contains status/cwd/detail; prefer it over index-only metadata.
            old = merged.get(s.id)
            if old and old.source == s.source and old.cwd and not s.cwd: s.cwd = old.cwd
            if old and old.title and not s.title: s.title = old.title
            merged[s.id] = s
    return sorted(merged.values(), key=lambda x: x.updated_at or "", reverse=True)[:max_sessions]
