import json
import re

from vibeye_agent.model import Session
from vibeye_agent.sources import collect_files

def test_collect_files(tmp_path):
    index = tmp_path / "index.jsonl"
    sessions = tmp_path / "sessions"; sessions.mkdir()
    index.write_text(json.dumps({"id":"a","thread_name":"hello","updated_at":"2026-01-01T00:00:00Z"})+"\n")
    (sessions / "a.jsonl").write_text("\n".join([
        json.dumps({"type":"session_meta","payload":{"session_id":"a","cwd":"/tmp"},"timestamp":"2026-01-01T00:00:00Z"}),
        json.dumps({"type":"event_msg","payload":{"type":"task_started"},"timestamp":"2026-01-01T00:00:01Z"})
    ]))
    cfg = {"max_sessions":6,"sources":{"codex_index":str(index),"codex_sessions_dir":str(sessions),"claude_sessions_glob":str(tmp_path/"none"),"hook_spool":str(tmp_path/"spool")}}
    result = collect_files(cfg)
    assert len(result) == 1
    assert result[0].status == "working"
    assert result[0].cwd == "/tmp"

def test_collects_codex_token_usage_and_ttft_from_session(tmp_path):
    sessions = tmp_path / "sessions"; sessions.mkdir()
    (sessions / "a.jsonl").write_text("\n".join([
        json.dumps({"type": "session_meta", "payload": {"session_id": "a"}, "timestamp": "2026-01-01T00:00:00Z"}),
        json.dumps({"type": "event_msg", "payload": {"type": "token_count", "info": {
            "total_token_usage": {"input_tokens": 120, "cached_input_tokens": 20, "output_tokens": 30, "reasoning_output_tokens": 5, "total_tokens": 130},
            "last_token_usage": {"input_tokens": 70, "output_tokens": 30, "total_tokens": 80},
            "model_context_window": 258400,
        }}, "timestamp": "2026-01-01T00:00:01Z"}),
        json.dumps({"type": "event_msg", "payload": {"type": "task_complete", "duration_ms": 900, "time_to_first_token_ms": 250}, "timestamp": "2026-01-01T00:00:02Z"}),
    ]))
    cfg = {"max_sessions": 6, "sources": {"codex_index": str(tmp_path / "missing"), "codex_sessions_dir": str(sessions), "claude_sessions_glob": str(tmp_path / "none"), "hook_spool": str(tmp_path / "spool")}}

    session = collect_files(cfg)[0].public()

    assert session["metrics"] == {
        "usage": {"input_tokens": 120, "cached_input_tokens": 20, "output_tokens": 30, "reasoning_output_tokens": 5, "total_tokens": 130},
        "last_usage": {"input_tokens": 70, "output_tokens": 30, "total_tokens": 80},
        "context_window": 258400,
        "ttft_ms": 250,
        "turn_duration_ms": 900,
    }

    assert session["token_count"] == 130
    assert session["ttft_ms"] == 250


def test_collects_nested_codex_session_directories(tmp_path):
    sessions = tmp_path / "sessions" / "2026" / "09" / "04"
    sessions.mkdir(parents=True)
    (sessions / "nested.jsonl").write_text("\n".join([
        json.dumps({"type": "session_meta", "payload": {"session_id": "nested"}, "timestamp": "2026-09-04T00:00:00Z"}),
        json.dumps({"type": "event_msg", "payload": {"type": "token_count", "info": {
            "total_token_usage": {"total_tokens": 42}, "last_token_usage": {"total_tokens": 10}
        }}, "timestamp": "2026-09-04T00:00:01Z"}),
    ]))
    cfg = {"max_sessions": 6, "sources": {"codex_index": str(tmp_path / "missing"), "codex_sessions_dir": str(tmp_path / "sessions"), "claude_sessions_glob": str(tmp_path / "none")}}

    session = collect_files(cfg)[0]

    assert session.id == "nested"
    assert session.token_count == 42


def test_collects_codex_archived_sessions(tmp_path):
    archived = tmp_path / "archived"; archived.mkdir()
    (archived / "archived.jsonl").write_text("\n".join([
        json.dumps({"type": "session_meta", "payload": {"session_id": "archived"}, "timestamp": "2026-09-04T00:00:00Z"}),
        json.dumps({"type": "event_msg", "payload": {"type": "task_started"}, "timestamp": "2026-09-04T00:00:01Z"}),
    ]))
    cfg = {"max_sessions": 6, "sources": {
        "codex_sessions_dir": str(tmp_path / "missing"),
        "codex_archived_sessions_dir": str(archived),
    }}

    session = collect_files(cfg)[0]

    assert session.id == "archived"
    assert session.status == "working"


def test_session_public_includes_host_local_time_without_age():
    public = Session("id", "codex", updated_at="2026-09-04T00:00:00Z").public()

    assert "age_s" not in public
    assert re.fullmatch(r"\d{4}-\d{2}-\d{2} \d{2}:\d{2}", public["updated_local"])


def test_ignores_codex_injected_context_when_extracting_title(tmp_path):
    sessions = tmp_path / "sessions"; sessions.mkdir()
    (sessions / "context.jsonl").write_text("\n".join([
        json.dumps({"type": "session_meta", "payload": {"session_id": "context"}, "timestamp": "2026-09-04T00:00:00Z"}),
        json.dumps({"type": "response_item", "payload": {"type": "message", "role": "user", "content": [
            {"type": "input_text", "text": "<recommended_plugins>\n..."},
            {"type": "input_text", "text": "# AGENTS.md instructions\n..."},
        ]}}),
        json.dumps({"type": "response_item", "payload": {"type": "message", "role": "user", "content": [
            {"type": "input_text", "text": "真正的用户请求"},
        ]}}),
    ]))
    cfg = {"max_sessions": 6, "sources": {"codex_sessions_dir": str(sessions)}}

    session = collect_files(cfg)[0]

    assert session.title == "真正的用户请求"

def test_collects_paseo_agents_for_any_provider(tmp_path):
    agents = tmp_path / "paseo" / "agents" / "workspace"
    agents.mkdir(parents=True)
    (agents / "pi.json").write_text(json.dumps({
        "id": "pi-agent", "provider": "pi", "title": "Pi task", "cwd": "/pi",
        "lastStatus": "running", "updatedAt": "2026-01-01T00:00:01Z",
    }))
    (agents / "opencode.json").write_text(json.dumps({
        "id": "opencode-agent", "provider": "opencode", "title": "OpenCode task", "cwd": "/open",
        "lastStatus": "idle", "requiresAttention": True, "attentionReason": "Permission approval required",
        "updatedAt": "2026-01-01T00:00:02Z",
    }))
    cfg = {"max_sessions": 6, "sources": {"paseo_agents_glob": str(tmp_path / "paseo" / "agents" / "**" / "*.json")}}
    result = collect_files(cfg)
    by_id = {session.id: session for session in result}
    assert by_id["paseo:pi-agent"].source == "[PI]"
    assert by_id["paseo:pi-agent"].status == "working"
    assert by_id["paseo:opencode-agent"].source == "[OC]"
    assert by_id["paseo:opencode-agent"].status == "waiting_permission"
