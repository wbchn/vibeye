import json, logging

class Publisher:
    def __init__(self, cfg, dry_run=False):
        self.cfg, self.dry_run = cfg, dry_run
        self.client = None
        if not dry_run:
            import paho.mqtt.client as mqtt
            self.client = mqtt.Client()
            if cfg.get("username"): self.client.username_pw_set(cfg["username"], cfg.get("password"))
            self.client.will_set(self.topic("availability"), "offline", qos=1, retain=True)
            self.client.connect(cfg.get("host", "127.0.0.1"), int(cfg.get("port", 1883)), 60)
            self.client.loop_start()
            self.publish("availability", "online", retain=True)
    def topic(self, name): return self.cfg.get("topic_prefix", "vibeye/agents") + "/" + name
    def publish(self, name, payload, retain=False):
        text = payload if isinstance(payload, str) else json.dumps(payload, ensure_ascii=False, separators=(",", ":"))
        if self.dry_run: print(self.topic(name), text)
        else: self.client.publish(self.topic(name), text, qos=int(self.cfg.get("qos", 1)), retain=retain)
