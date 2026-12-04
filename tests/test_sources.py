import json

from vibeye_agent.adapters import ClaudeAdapter, CodexAdapter, PaseoAdapter


def _write_jsonl(path, rows, mode="w"):
    with path.open(mode, encoding="utf-8") as handle:
        for row in rows:
            handle.write(json.dumps(row) + "\n")


def test_codex_collects_nested_and_archived_rollouts_incrementally(tmp_path):
    sessions = tmp_path / "sessions" / "2026" / "09" / "04"
    archived = tmp_path / "archived"
    sessions.mkdir(parents=True)
    archived.mkdir()
    active_path = sessions / "active.jsonl"
    stamp = "2026-09-04T00:00:00Z"
    _write_jsonl(active_path, [
        {"type": "session_meta", "timestamp": stamp, "payload": {"id": "active", "cwd": "/repo"}},
        {"type": "response_item", "payload": {"role": "user", "content": [
            {"text": "<recommended_plugins>"},
        ]}},
        {"type": "response_item", "payload": {"role": "user", "content": [
            {"text": "<environment_context>cwd</environment_context>"
                     "<external_codex_apps_open_page>{}</external_codex_apps_open_page>"
                     "\n修复任务标题"},
        ]}},
        {"type": "event_msg", "payload": {"type": "task_started"}},
        {"type": "event_msg", "payload": {"type": "token_count", "info": {
            "total_token_usage": {"total_tokens": 130},
            "last_token_usage": {"total_tokens": 80},
            "model_context_window": 258400,
        }}},
    ])
    _write_jsonl(archived / "old.jsonl", [
        {"type": "session_meta", "timestamp": stamp, "payload": {"id": "archived"}},
    ])
    adapter = CodexAdapter({
        "codex_sessions_dir": str(tmp_path / "sessions"),
        "codex_archived_sessions_dir": str(archived),
    })

    observations = {item.session_id: item for item in adapter.poll()}
    assert set(observations) == {"active", "archived"}
    active = observations["active"]
    assert (active.title, active.project, active.status) == ("修复任务标题", "/repo", "working")
    assert active.token_metrics == {
        "usage": {"total_tokens": 130},
        "last_usage": {"total_tokens": 80},
        "context_window": 258400,
    }
    assert adapter.poll() == []

    _write_jsonl(active_path, [
        {"type": "event_msg", "timestamp": "2026-09-04T00:00:01Z",
         "payload": {"type": "task_complete", "time_to_first_token_ms": 180}},
    ], mode="a")
    completed, = adapter.poll()
    assert completed.session_id == "active"
    assert completed.status == "completed"
    assert completed.token_metrics["usage"]["total_tokens"] == 130
    assert completed.token_metrics["ttft_ms"] == 180


def test_claude_reads_project_rollout(tmp_path):
    project = tmp_path / "project"
    project.mkdir()
    _write_jsonl(project / "claude-session.jsonl", [
        {"type": "assistant", "timestamp": "2026-09-04T00:00:00Z", "message": {"content": []}},
    ])

    adapter = ClaudeAdapter({"claude_sessions_glob": str(tmp_path / "*" / "*.jsonl")})
    observation, = adapter.poll()

    assert observation.provider == "claude"
    assert observation.session_id == "claude-session"
    assert observation.observed_at == "2026-09-04T00:00:00Z"


def test_paseo_collects_agents_from_multiple_providers(tmp_path):
    workspace = tmp_path / "workspace"
    workspace.mkdir()
    (workspace / "pi.json").write_text(json.dumps({"id": "pi-agent", "provider": "pi", "lastStatus": "running"}))
    (workspace / "opencode.json").write_text(json.dumps({
        "id": "opencode-agent", "provider": "opencode",
        "lastStatus": "running", "requiresAttention": True,
    }))

    adapter = PaseoAdapter({"paseo_agents_glob": str(tmp_path / "**" / "*.json")})
    statuses = {item.provider: item.status for item in adapter.poll()}

    assert statuses == {"pi": "working", "opencode": "waiting_user"}
