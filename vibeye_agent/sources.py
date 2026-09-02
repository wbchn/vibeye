import glob, json, os
from typing import Dict, List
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

def _session_from_file(path, source):
    rows = _read_jsonl(path)
    if not rows: return None
    meta = next((x.get("payload", {}) for x in rows if x.get("type") == "session_meta"), {})
    sid = meta.get("session_id") or meta.get("id") or os.path.basename(path).split(".")[0]
    title, cwd, latest = "", meta.get("cwd", ""), ""
    state = "idle"
    detail = ""
    for row in rows:
        payload = row.get("payload", {})
        latest = row.get("timestamp") or latest
        if row.get("type") == "turn_context": cwd = payload.get("cwd") or cwd
        if row.get("type") == "response_item":
            role = payload.get("role")
            content = payload.get("content") or []
            text = " ".join(x.get("text", "") for x in content if isinstance(x, dict))
            if role == "user" and not title: title = text.strip().splitlines()[0][:120]
        patch = event_to_patch(row)
        if patch["status"] != "unknown": state, detail = patch["status"], patch["detail"]
    return Session(sid, source, title, cwd, state, latest or now_iso(), detail).normalized()

def collect_files(config) -> List[Session]:
    sources = config["sources"]
    candidates = []
    index = os.path.expanduser(sources.get("codex_index", ""))
    for row in _read_jsonl(index):
        candidates.append(Session(row.get("id", ""), "codex", row.get("thread_name", ""), "", "idle", row.get("updated_at", "")))
    for path in glob.glob(os.path.expanduser(os.path.join(sources.get("codex_sessions_dir", ""), "*.jsonl"))):
        s = _session_from_file(path, "codex")
        if s: candidates.append(s)
    for path in glob.glob(os.path.expanduser(sources.get("claude_sessions_glob", ""))):
        s = _session_from_file(path, "claude")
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
    return sorted(merged.values(), key=lambda x: x.updated_at or "", reverse=True)[:int(config.get("max_sessions", 6))]
