import json

from vibeye_agent.hooks import CODEX_EVENTS, HOOK_MARKER, install, status, uninstall


def test_install_preserves_existing_hooks_and_is_idempotent(tmp_path):
    hooks_path = tmp_path / "hooks.json"
    spool_path = tmp_path / "events.jsonl"
    paseo = {"type": "command", "command": "paseo hooks codex Stop", "timeout": 10}
    hooks_path.write_text(json.dumps({"hooks": {"Stop": [{"matcher": "", "hooks": [paseo]}]}}))

    changed, backup = install(tmp_path, hooks_path, spool_path)
    assert changed is True
    assert backup is not None and backup.exists()
    payload = json.loads(hooks_path.read_text())
    for event in CODEX_EVENTS:
        commands = [hook["command"] for group in payload["hooks"][event] for hook in group["hooks"]]
        assert any(HOOK_MARKER in command for command in commands)
    assert payload["hooks"]["Stop"][0]["hooks"][0] == paseo

    changed, backup = install(tmp_path, hooks_path, spool_path)
    assert changed is False
    assert backup is None
    assert status(hooks_path, spool_path)["installed_events"] == list(CODEX_EVENTS)


def test_uninstall_only_removes_vibeye_hooks(tmp_path):
    hooks_path = tmp_path / "hooks.json"
    paseo = {"type": "command", "command": "paseo hooks codex Stop"}
    hooks_path.write_text(json.dumps({"hooks": {"Stop": [{"matcher": "", "hooks": [paseo]}]}}))
    install(tmp_path, hooks_path, tmp_path / "events.jsonl")

    changed, backup = uninstall(hooks_path)
    assert changed is True
    assert backup is not None and backup.exists()
    payload = json.loads(hooks_path.read_text())
    assert payload["hooks"]["Stop"][0]["hooks"] == [paseo]
    assert status(hooks_path)["installed_events"] == []
