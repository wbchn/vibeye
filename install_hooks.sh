#!/usr/bin/env bash
set -euo pipefail

# Install the hook adapter and merge supported CLI hook configuration.
repo_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
vibeye_dir="${VIBEYE_DIR:-$HOME/.vibeye}"
hook_dir="$vibeye_dir/scripts"
hook_path="$hook_dir/agent_hook.py"
spool_path="$vibeye_dir/events.jsonl"

mkdir -p "$hook_dir"
install -m 0755 "$repo_dir/scripts/agent_hook.py" "$hook_path"
touch "$spool_path"
chmod 0600 "$spool_path"

python3 - "$HOME" "$hook_path" "$spool_path" <<'PY'
import json
import os
import shutil
import shlex
import sys
import tempfile
from datetime import datetime

home, hook_path, spool_path = sys.argv[1:]
command = f"VIBEYE_SOURCE={{source}} VIBEYE_SPOOL={shlex.quote(spool_path)} {shlex.quote(hook_path)} {{source}}"

def backup(path):
    stamp = datetime.now().strftime("%Y%m%d%H%M%S")
    target = f"{path}.bak.{stamp}"
    shutil.copy2(path, target)
    return target

def write_json(path, data):
    mode = os.stat(path).st_mode & 0o777 if os.path.exists(path) else 0o600
    directory = os.path.dirname(path) or "."
    fd, temporary = tempfile.mkstemp(prefix=".vibeye-", dir=directory, text=True)
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as stream:
            json.dump(data, stream, indent=2, ensure_ascii=False)
            stream.write("\n")
        os.chmod(temporary, mode)
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)

def load(path):
    if not os.path.exists(path):
        return {}
    try:
        with open(path, encoding="utf-8") as stream:
            value = json.load(stream)
        if not isinstance(value, dict):
            raise ValueError("top-level JSON value is not an object")
        return value
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        print(f"skip {path}: invalid JSON ({exc})", file=sys.stderr)
        return None

def configure_codex():
    config_dir = os.path.join(home, ".codex")
    path = os.path.join(config_dir, "hooks.json")
    if not (os.path.isdir(config_dir) or os.path.exists(path) or shutil.which("codex")):
        print("Codex not detected; skipped ~/.codex/hooks.json")
        return
    os.makedirs(config_dir, exist_ok=True)
    data = load(path)
    if data is None:
        return
    events = ("UserPromptSubmit", "PreToolUse", "PostToolUse", "PermissionRequest", "Stop")
    changed = False
    for event in events:
        entries = data.setdefault(event, [])
        if not isinstance(entries, list):
            print(f"skip Codex event {event}: expected an array", file=sys.stderr)
            continue
        item = {"type": "command", "command": command.format(source="codex")}
        if not any(isinstance(x, dict) and x.get("type") == "command" and x.get("command") == item["command"] for x in entries):
            entries.append(item)
            changed = True
    if changed:
        old = backup(path) if os.path.exists(path) else None
        write_json(path, data)
        print(f"Configured Codex hooks{f' (backup: {old})' if old else ''}")
    else:
        print("Codex hooks already configured")

def configure_claude():
    config_dir = os.path.join(home, ".claude")
    path = os.path.join(config_dir, "settings.json")
    if not (os.path.isdir(config_dir) or os.path.exists(path) or shutil.which("claude")):
        print("Claude Code not detected; skipped ~/.claude/settings.json")
        return
    os.makedirs(config_dir, exist_ok=True)
    data = load(path)
    if data is None:
        return
    hooks = data.setdefault("hooks", {})
    if not isinstance(hooks, dict):
        print("skip Claude Code hooks: settings.hooks is not an object", file=sys.stderr)
        return
    events = ("UserPromptSubmit", "Notification", "Stop", "StopFailure", "SessionEnd")
    changed = False
    for event in events:
        entries = hooks.setdefault(event, [])
        if not isinstance(entries, list):
            print(f"skip Claude Code event {event}: expected an array", file=sys.stderr)
            continue
        item = {"matcher": "", "hooks": [{"type": "command", "command": command.format(source="claude")}]}
        if not any(isinstance(x, dict) and any(isinstance(h, dict) and h.get("type") == "command" and h.get("command") == item["hooks"][0]["command"] for h in x.get("hooks", [])) for x in entries):
            entries.append(item)
            changed = True
    if changed:
        old = backup(path) if os.path.exists(path) else None
        write_json(path, data)
        print(f"Configured Claude Code hooks{f' (backup: {old})' if old else ''}")
    else:
        print("Claude Code hooks already configured")

def configure_paseo():
    config_dir = os.path.join(home, ".paseo")
    path = os.path.join(config_dir, "config.json")
    if not os.path.exists(path):
        print("Paseo not detected; skipped ~/.paseo/config.json")
        return
    data = load(path)
    if data is None:
        return
    daemon = data.setdefault("daemon", {})
    if not isinstance(daemon, dict):
        print("skip Paseo hooks: daemon is not an object", file=sys.stderr)
        return
    if daemon.get("enableTerminalAgentHooks") is True:
        print("Paseo terminal agent hooks already enabled")
        return
    daemon["enableTerminalAgentHooks"] = True
    old = backup(path)
    write_json(path, data)
    print(f"Enabled Paseo terminal agent hooks (backup: {old})")

configure_codex()
configure_claude()
configure_paseo()
print(f"Installed hook adapter: {hook_path}")
print(f"Event spool: {spool_path}")
PY
