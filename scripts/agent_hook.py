#!/usr/bin/env python3
"""CLI hook adapter: quickly append a JSON event to the local spool."""
try:
    import fcntl
except ImportError:  # Windows has no fcntl; append is still a single write.
    fcntl = None
import json
import os
import sys
import time

source = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("VIBEYE_SOURCE", "unknown")
path = os.path.expanduser(os.environ.get("VIBEYE_SPOOL", "~/.vibeye/events.jsonl"))
parent = os.path.dirname(path)
if parent:
    os.makedirs(parent, mode=0o700, exist_ok=True)
raw = sys.stdin.read().strip()
try:
    data = json.loads(raw) if raw else {}
except ValueError:
    data = {"message": raw}
data["source"] = source
data["received_at"] = time.time()

# A hook is allowed to run concurrently with other hooks. flock + one write keeps
# each JSON document intact even when Codex emits events in parallel.
fd = os.open(path, os.O_WRONLY | os.O_APPEND | os.O_CREAT, 0o600)
try:
    with os.fdopen(fd, "a", encoding="utf-8") as handle:
        fd = -1
        if fcntl:
            fcntl.flock(handle.fileno(), fcntl.LOCK_EX)
        try:
            handle.write(json.dumps(data, ensure_ascii=False, separators=(",", ":")) + "\n")
            handle.flush()
        finally:
            if fcntl:
                fcntl.flock(handle.fileno(), fcntl.LOCK_UN)
finally:
    if fd >= 0:
        os.close(fd)
