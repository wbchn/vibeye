"""MQTT v2 host transport."""
from __future__ import annotations

import json
import logging
import ssl
import re
from typing import Any, Dict

from .model import now_iso


class Publisher:
    def __init__(self, cfg, host_id: str | None = None, dry_run: bool = False):
        self.cfg = cfg
        self.host_id = str(host_id or cfg.get("host_id") or "host")
        if not re.fullmatch(r"[A-Za-z0-9._-]{1,64}", self.host_id):
            raise ValueError("host_id must contain only letters, digits, dot, underscore, or hyphen")
        public_hosts = {"broker.emqx.io", "test.mosquitto.org", "broker.hivemq.com"}
        anonymous_public = str(cfg.get("host", "")).lower() in public_hosts and not cfg.get("username")
        if anonymous_public and not cfg.get("allow_anonymous_public_broker", False):
            raise ValueError(
                "anonymous public MQTT brokers require mqtt.allow_anonymous_public_broker=true"
            )
        if anonymous_public:
            logging.warning(
                "using anonymous public MQTT broker %s; published status is publicly accessible",
                cfg.get("host"),
            )
        self.dry_run = dry_run
        self.client = None
        self._retained: Dict[str, str] = {}
        if not dry_run:
            import paho.mqtt.client as mqtt
            try:
                self.client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=cfg.get("client_id", f"vibeye-host-{self.host_id}"))
            except (AttributeError, TypeError):
                self.client = mqtt.Client(client_id=cfg.get("client_id", f"vibeye-host-{self.host_id}"))
            if cfg.get("username"):
                self.client.username_pw_set(cfg["username"], cfg.get("password"))
            tls = cfg.get("tls", {})
            if tls.get("enabled"):
                self.client.tls_set(
                    ca_certs=tls.get("ca_file"), certfile=tls.get("cert_file"),
                    keyfile=tls.get("key_file"), cert_reqs=ssl.CERT_REQUIRED,
                )
                if tls.get("insecure"):
                    self.client.tls_insecure_set(True)
            offline = self._json({
                "schema": 2, "host_id": self.host_id, "status": "offline", "observed_at": now_iso(),
            })
            self.client.will_set(self.topic("availability"), offline, qos=1, retain=True)
            self.client.on_connect = self._on_connect
            self.client.reconnect_delay_set(min_delay=1, max_delay=8)
            self.client.connect_async(cfg.get("host", "127.0.0.1"), int(cfg.get("port", 1883)), int(cfg.get("keepalive_s", 30)))
            self.client.loop_start()

    def _on_connect(self, client, userdata, flags, reason_code, properties=None):
        try:
            connected = int(reason_code) == 0
        except (TypeError, ValueError):
            connected = str(reason_code).lower() in {"success", "0"}
        if not connected:
            logging.error("MQTT connection rejected: %s", reason_code)
            return
        client.publish(self.topic("availability"), self._json({
            "schema": 2, "host_id": self.host_id, "status": "online", "observed_at": now_iso(),
        }), qos=1, retain=True)
        for topic, payload in self._retained.items():
            client.publish(topic, payload, qos=1, retain=True)

    def topic(self, name: str) -> str:
        return f"vibeye/v2/hosts/{self.host_id}/{name}"

    @staticmethod
    def _json(payload: Dict[str, Any]) -> str:
        return json.dumps(payload, ensure_ascii=False, separators=(",", ":"))

    def publish(self, name, payload, retain=False):
        text = payload if isinstance(payload, str) else self._json(payload)
        topic = self.topic(name)
        qos = 0 if name == "heartbeat" else 1
        if retain:
            self._retained[topic] = text
        if self.dry_run:
            print(topic, text)
            return
        info = self.client.publish(topic, text, qos=qos, retain=retain)
        if hasattr(info, "rc") and info.rc != 0:
            logging.error("MQTT publish failed for %s: rc=%s", topic, info.rc)
        if self.cfg.get("wait_for_publish", True) and qos and getattr(info, "rc", 1) == 0 and hasattr(info, "wait_for_publish"):
            info.wait_for_publish(timeout=float(self.cfg.get("publish_timeout_s", 5)))
