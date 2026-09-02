#!/usr/bin/env python3
"""CLI hook adapter: reads the tool's JSON stdin and appends one event to spool."""
import json, os, sys, time
source = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("VIBEYE_SOURCE", "unknown")
path = os.path.expanduser(os.environ.get("VIBEYE_SPOOL", "~/.vibeye/events.jsonl"))
os.makedirs(os.path.dirname(path), exist_ok=True)
raw = sys.stdin.read().strip()
try: data = json.loads(raw) if raw else {}
except ValueError: data = {"message": raw}
data["source"] = source
data["received_at"] = time.time()
with open(path, "a", encoding="utf-8") as f:
    f.write(json.dumps(data, ensure_ascii=False) + "\n")
