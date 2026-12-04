import json

from vibeye_agent.daemon import Monitor
from vibeye_agent.model import now_iso


class Publisher:
    def __init__(self):
        self.messages = []

    def publish(self, name, payload, retain=False):
        self.messages.append((name, payload, retain))


def test_monitor_projects_rollout_and_publishes_snapshot_only_on_change(tmp_path):
    rollout = tmp_path / "session.jsonl"
    rollout.write_text("\n".join(json.dumps(row) for row in [
        {"type": "session_meta", "timestamp": now_iso(), "payload": {"id": "raw-id", "cwd": "/private/project"}},
        {"type": "response_item", "payload": {"role": "user", "content": [{"text": "Build the display"}]}},
        {"type": "event_msg", "payload": {"type": "task_started"}},
        {"type": "event_msg", "payload": {"type": "token_count", "info": {
            "total_token_usage": {"total_tokens": 123},
        }}},
    ]) + "\n", encoding="utf-8")
    publisher = Publisher()
    monitor = Monitor({"host_id": "host", "sources": {
        "codex_sessions_dir": str(rollout),
        "hook_spool": str(tmp_path / "events"),
    }}, publisher)

    monitor.run_once()
    monitor.run_once()

    (payload, retain), = [(body, retained) for name, body, retained in publisher.messages if name == "snapshot"]
    assert retain is True
    assert payload["schema"] == 2
    assert payload["host_id"] == "host"
    session, = payload["sessions"]
    assert session["id"] != "raw-id"
    assert session["status"] == "working"
    assert session["display_title"] == "Build the display"
    assert session["project"] == "project"
    assert session["metrics"] == {"tokens": 123}
    assert payload["usage"]["codex"] == {"state": "unavailable"}

    publisher.messages.clear()
    with rollout.open("a", encoding="utf-8") as handle:
        handle.write('{"type":"event_msg","payload":{"type":"task_complete"}}\n')
    monitor.run_once()

    (updated, retain), = [(body, retained) for name, body, retained in publisher.messages if name == "snapshot"]
    assert retain is True
    assert updated["sessions"][0]["status"] == "completed"
    assert updated["revision"] > payload["revision"]


def test_hook_events_are_deduplicated_and_revision_survives_restart(tmp_path):
    spool = tmp_path / "events.jsonl"
    event = '{"session_id":"session-1","hook_event_name":"PreToolUse"}\n'
    config = {"host_id": "host", "sources": {"hook_spool": str(spool)}}
    publisher = Publisher()
    monitor = Monitor(config, publisher)
    monitor.run_once()
    spool.write_text(event + event, encoding="utf-8")

    monitor.run_once()

    (payload, retain), = [(body, retained) for name, body, retained in publisher.messages if name == "event"]
    assert payload["status"] == "working"
    assert retain is False

    restarted_publisher = Publisher()
    restarted = Monitor(config, restarted_publisher)
    restarted.run_once()

    assert restarted.revision > payload["revision"]
    assert all(name != "event" for name, _, _ in restarted_publisher.messages)
