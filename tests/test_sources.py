import json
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
