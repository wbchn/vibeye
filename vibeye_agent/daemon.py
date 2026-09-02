import json, os, time, logging
from collections import deque
from threading import RLock
from .model import now_iso
from .sources import collect_files
from .normalize import event_to_patch

class Monitor:
    def __init__(self, config, publisher):
        self.config, self.publisher, self.state = config, publisher, {}
        self.events = deque(maxlen=100)
        self.last_snapshot = {"schema": 1, "device_id": config.get("device_id", "host"), "generated_at": now_iso(), "sessions": []}
        self.lock = RLock()
        self.spool = os.path.expanduser(config["sources"].get("hook_spool", "~/.vibeye/events.jsonl"))
        self.offset = 0
    def consume_hooks(self):
        try:
            with open(self.spool, encoding="utf-8") as f:
                f.seek(self.offset)
                for line in f:
                    try:
                        event = json.loads(line); patch = event_to_patch(event)
                        if patch["id"]:
                            with self.lock:
                                self.state.setdefault(patch["id"], {}).update(patch); self.events.append(patch)
                            self.publisher.publish("event", patch)
                    except ValueError: pass
                self.offset = f.tell()
        except OSError: pass
    def snapshot(self):
        sessions = {s.id: s for s in collect_files(self.config)}
        for sid, patch in self.state.items():
            if sid in sessions:
                for k, v in patch.items():
                    if k == "status" or v: setattr(sessions[sid], k, v)
        return {"schema": 1, "device_id": self.config.get("device_id", "host"), "generated_at": now_iso(), "sessions": [s.public() for s in sessions.values()]}
    def debug_state(self):
        with self.lock:
            return {"snapshot": self.last_snapshot, "events": list(self.events)}
    def run_once(self):
        self.consume_hooks()
        snap = self.snapshot()
        with self.lock: self.last_snapshot = snap
        self.publisher.publish("snapshot", snap, retain=True)
    def run(self, once=False):
        while True:
            self.run_once()
            if once: return
            time.sleep(float(self.config.get("poll_interval_s", 2)))
