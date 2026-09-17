import json

from vibeye_agent.daemon import Monitor
from vibeye_agent.model import Session


class Publisher:
    def __init__(self):
        self.messages = []

    def publish(self, name, payload, retain=False):
        self.messages.append((name, payload, retain))


def test_mqtt_snapshot_is_compact_and_only_published_on_change(monkeypatch, tmp_path):
    publisher = Publisher()
    monitor = Monitor({"host_id": "host", "retention_hours": 10000, "sources": {"hook_spool": str(tmp_path / "events")}}, publisher)
    session = Session(
        "session-1", "codex", "A title that is deliberately longer than the TFT row width",
        "/private/project", "working", "2026-09-05T02:30:00Z", "tool is running",
        metrics={"usage": {"total_tokens": 123}}, token_count=123, ttft_ms=42,
    )
    monkeypatch.setattr("vibeye_agent.daemon.collect_files", lambda _: [session])

    monitor.run_once()
    monitor.run_once()

    snapshots = [message for message in publisher.messages if message[0] == "snapshot"]
    assert len(snapshots) == 1
    payload = snapshots[0][1]
    assert snapshots[0][2] is True
    assert payload["schema"] == 2
    assert payload["host_id"] == "host"
    assert payload["revision"] == 1
    assert payload["usage"]["codex"]["state"] == "unavailable"
    assert payload["sessions"] == [{
        "id": monitor.projector._opaque_id("codex", "session-1"),
        "provider": "codex", "status": "working", "attention": False,
        "stale": False, "display_title": "A title that is deliberately longer than the TF…",
        "project": "project", "activity": "working", "observed_at": "2026-09-05T02:30:00Z",
        "metrics": {"tokens": 123},
    }]


def test_hook_events_publish_only_when_status_changes(tmp_path):
    publisher = Publisher()
    monitor = Monitor({"sources": {"hook_spool": str(tmp_path / "events")}}, publisher)
    monitor.run_once()
    event = '{"session_id":"session-1","hook_event_name":"PreToolUse"}\n'
    (tmp_path / "events").write_text(event + event)

    monitor.run_once()

    events = [message for message in publisher.messages if message[0] == "event"]
    assert len(events) == 1
    assert events[0][1]["schema"] == 2
    assert events[0][1]["status"] == "working"
    assert events[0][1]["revision"] > 1
    assert events[0][2] is False
    assert len(monitor.events) == 1


def test_recent_events_are_limited_to_ten(tmp_path):
    publisher = Publisher()
    monitor = Monitor({"sources": {"hook_spool": str(tmp_path / "events")}}, publisher)
    rows = [json.dumps({"session_id": f"session-{i}", "hook_event_name": "PreToolUse"}) for i in range(12)]
    (tmp_path / "events").write_text("\n".join(rows) + "\n")

    monitor.consume_hooks()

    assert len(monitor.events) == 10
    assert monitor.events[0]["id"] == "session-2"
