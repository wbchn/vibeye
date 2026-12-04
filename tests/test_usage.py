import json
import os
from datetime import datetime, timedelta, timezone

from vibeye_agent.usage import CodexDailyTokenTracker


def _row(stamp, total):
    return {
        "type": "event_msg",
        "timestamp": stamp,
        "payload": {
            "type": "token_count",
            "info": {"total_token_usage": {"total_tokens": total}},
        },
    }


def _write_session(path, session_id, rows, modified):
    path.parent.mkdir(parents=True, exist_ok=True)
    content = [{"type": "session_meta", "payload": {"session_id": session_id}}, *rows]
    path.write_text("\n".join(json.dumps(row) for row in content) + "\n")
    stamp = modified.timestamp()
    os.utime(path, (stamp, stamp))


def test_daily_tokens_aggregate_by_local_day_without_counting_duplicate_rollouts(tmp_path):
    sessions = tmp_path / "sessions"
    archived = tmp_path / "archived"
    local = timezone(timedelta(hours=8))
    now = datetime(2026, 9, 25, 12, tzinfo=local)
    modified = datetime(2026, 9, 25, 3, tzinfo=timezone.utc)
    first_rows = [
        _row("2026-09-24T15:50:00Z", 100),
        _row("2026-09-24T16:30:00Z", 160),
        _row("2026-09-24T17:00:00Z", 220),
        _row("2026-09-24T18:00:00Z", 20),
    ]
    _write_session(sessions / "a.jsonl", "a", first_rows, modified)
    _write_session(archived / "a-copy.jsonl", "a", first_rows, modified)
    second = sessions / "b.jsonl"
    _write_session(second, "b", [_row("2026-09-24T17:30:00Z", 50)], modified)
    tracker = CodexDailyTokenTracker({
        "codex_sessions_dir": str(sessions),
        "codex_archived_sessions_dir": str(archived),
    }, local)

    assert tracker.get_daily(now) == {"date": "2026-09-25", "tokens": 190}

    with second.open("a") as handle:
        handle.write(json.dumps(_row("2026-09-25T03:30:00Z", 80)) + "\n")
    later = datetime(2026, 9, 25, 4, tzinfo=timezone.utc).timestamp()
    os.utime(second, (later, later))
    assert tracker.get_daily(now) == {"date": "2026-09-25", "tokens": 220}


def test_daily_tokens_reset_on_new_day_and_recover_from_file_rotation(tmp_path):
    sessions = tmp_path / "sessions"
    path = sessions / "session.jsonl"
    first_day = datetime(2026, 9, 25, 12, tzinfo=timezone.utc)
    _write_session(path, "session", [_row("2026-09-25T10:00:00Z", 100)], first_day)
    tracker = CodexDailyTokenTracker({"codex_sessions_dir": str(sessions)}, timezone.utc)
    assert tracker.get_daily(first_day) == {"date": "2026-09-25", "tokens": 100}

    replacement = sessions / "replacement.jsonl"
    _write_session(replacement, "session", [_row("2026-09-25T11:00:00Z", 30)], first_day)
    replacement.replace(path)
    os.utime(path, (first_day.timestamp(), first_day.timestamp()))
    assert tracker.get_daily(first_day) == {"date": "2026-09-25", "tokens": 30}

    next_day = datetime(2026, 9, 26, 1, tzinfo=timezone.utc)
    with path.open("a") as handle:
        handle.write(json.dumps(_row("2026-09-26T00:30:00Z", 50)) + "\n")
    os.utime(path, (next_day.timestamp(), next_day.timestamp()))
    assert tracker.get_daily(next_day) == {"date": "2026-09-26", "tokens": 20}


def test_daily_tokens_are_omitted_without_timestamped_total_usage(tmp_path):
    sessions = tmp_path / "sessions"
    path = sessions / "unknown.jsonl"
    path.mkdir(parents=True, exist_ok=True)
    broken = path / "events.jsonl"
    broken.write_text(json.dumps({
        "type": "event_msg",
        "payload": {"info": {"last_token_usage": {"total_tokens": 10}}},
    }) + "\nnot-json\n")
    now = datetime(2026, 9, 25, 12, tzinfo=timezone.utc)
    os.utime(broken, (now.timestamp(), now.timestamp()))

    tracker = CodexDailyTokenTracker({"codex_sessions_dir": str(sessions)}, timezone.utc)
    assert tracker.get_daily(now) is None
