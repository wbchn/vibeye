import json
from datetime import datetime, timezone

from vibeye_agent.adapters import IncrementalJsonlReader
from vibeye_agent.model import SessionObservation
from vibeye_agent.privacy import PrivacyProjector
from vibeye_agent.store import ObservationStore, StateReducer
from vibeye_agent.daemon import Monitor


def test_observation_store_merges_fields_and_hook_wins_tie():
    store = ObservationStore()
    stamp = "2026-09-17T10:00:00Z"
    store.apply(SessionObservation("codex", "s", stamp, "rollout", status="working", title="Title", project="/secret/repo"))
    store.apply(SessionObservation("codex", "s", stamp, "hook", status="waiting_permission"))
    store.apply(SessionObservation("codex", "s", "2026-09-17T09:59:59Z", "index", title="Old"))

    session = store.sessions()[0]
    assert session["status"] == "waiting_permission"
    assert session["title"] == "Title"
    assert session["project"] == "/secret/repo"


def test_incremental_reader_handles_bad_lines_and_truncation(tmp_path):
    path = tmp_path / "events.jsonl"
    path.write_text('{"id":1}\nnot-json\n')
    reader = IncrementalJsonlReader()
    assert reader.read(str(path)) == [{"id": 1}]
    assert reader.read(str(path)) == []
    path.write_text('{"id":2}\n')
    assert reader.read(str(path)) == [{"id": 2}]
    assert reader.diagnostics.bad_lines == 1
    assert reader.diagnostics.truncations == 1


def test_incremental_reader_detects_same_size_in_place_rewrite(tmp_path):
    path = tmp_path / "events.jsonl"
    path.write_text('{"id":1}\n')
    reader = IncrementalJsonlReader()
    assert reader.read(str(path)) == [{"id": 1}]
    path.write_text('{"id":2}\n')
    assert reader.read(str(path)) == [{"id": 2}]


def test_reducer_priority_then_recency_and_limit():
    rows = [
        {"id": f"s{i}", "status": status, "observed_at": f"2026-09-17T1{i}:00:00Z"}
        for i, status in enumerate(("working", "completed", "waiting_user", "failed", "idle", "waiting_permission", "working"))
    ]
    result = StateReducer(6).reduce(rows, datetime(2026, 9, 17, 20, tzinfo=timezone.utc))
    assert [item["status"] for item in result] == [
        "waiting_permission", "waiting_user", "failed", "working", "working", "completed"
    ]


def test_store_prunes_sessions_outside_retention():
    store = ObservationStore()
    store.apply(SessionObservation("codex", "old", "2026-09-15T10:00:00Z", "rollout", status="completed"))
    store.apply(SessionObservation("codex", "new", "2026-09-17T10:00:00Z", "rollout", status="working"))
    assert store.prune(24, datetime(2026, 9, 17, 12, tzinfo=timezone.utc)) == 1
    assert [item["id"] for item in store.sessions()] == ["new"]


def test_privacy_projection_is_bounded_and_does_not_leak_paths():
    projector = PrivacyProjector("host", max_bytes=900)
    sessions = [{
        "id": "/Users/alice/.codex/session-secret",
        "provider": "codex", "status": "working", "title": "机" * 200,
        "project": "/Users/alice/private/repository", "activity": "raw tool args --token secret",
        "observed_at": "2026-09-17T10:00:00Z",
        "token_metrics": {"usage": {"total_tokens": 12}, "context_window": 100},
    }]
    payload = projector.snapshot(1, "2026-09-17T10:00:00Z", sessions, {"codex": {"state": "unavailable"}})
    encoded = json.dumps(payload, ensure_ascii=False, separators=(",", ":")).encode()
    assert len(encoded) <= 900
    assert b"/Users/alice" not in encoded
    assert b"tool args" not in encoded
    assert len(payload["sessions"][0]["display_title"]) <= 48


class _Publisher:
    def __init__(self):
        self.messages = []

    def publish(self, name, payload, retain=False):
        self.messages.append((name, payload, retain))


def test_revision_survives_restart_and_historical_hooks_do_not_alert(tmp_path):
    spool = tmp_path / "events.jsonl"
    spool.write_text('{"source":"codex","session_id":"s","hook_event_name":"PreToolUse","timestamp":"2026-09-17T10:00:00Z"}\n')
    config = {
        "retention_hours": 1000,
        "host_id": "host",
        "state_file": str(tmp_path / "state.json"),
        "sources": {"hook_spool": str(spool)},
    }
    first_publisher = _Publisher()
    first = Monitor(config, first_publisher)
    first.run_once()
    assert not [message for message in first_publisher.messages if message[0] == "event"]
    first_revision = first.revision

    second = Monitor(config, _Publisher())
    second.run_once()
    assert second.revision > first_revision
