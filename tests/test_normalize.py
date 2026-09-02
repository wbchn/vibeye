from vibeye_agent.normalize import classify

def test_statuses():
    assert classify({"type": "PermissionRequest"}) == "waiting_permission"
    assert classify({"type": "UserPromptSubmit"}) == "waiting_user"
    assert classify({"type": "task_started"}) == "working"
    assert classify({"type": "Stop"}) == "completed"
