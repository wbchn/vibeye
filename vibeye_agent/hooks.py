"""Safe installer and diagnostics for Codex command hooks."""
from __future__ import annotations

import json
import os
import shutil
import stat
import tempfile
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

CODEX_EVENTS = ("UserPromptSubmit", "PreToolUse", "PostToolUse", "PermissionRequest", "Stop")
HOOK_MARKER = "# vibeye-codex-hook"


def default_hooks_path() -> Path:
    return Path.home() / ".codex" / "hooks.json"


def default_spool_path() -> Path:
    return Path.home() / ".vibeye" / "events.jsonl"


def hook_command(project_root: Path, spool_path: Path) -> str:
    script = project_root.resolve() / "scripts" / "agent_hook.py"
    spool = spool_path.expanduser()
    return (
        f'VIBEYE_SOURCE=codex VIBEYE_SPOOL="{spool}" '
        f'"{script}" codex {HOOK_MARKER}'
    )


def _load_config(path: Path) -> dict[str, Any]:
    if not path.exists():
        return {"hooks": {}}
    try:
        payload = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        raise ValueError(f"invalid Codex hooks configuration: {path}: {exc}") from exc
    if not isinstance(payload, dict):
        raise ValueError(f"invalid Codex hooks configuration: root must be an object: {path}")
    hooks = payload.setdefault("hooks", {})
    if not isinstance(hooks, dict):
        raise ValueError(f"invalid Codex hooks configuration: hooks must be an object: {path}")
    return payload


def _is_vibeye_hook(item: Any) -> bool:
    return isinstance(item, dict) and HOOK_MARKER in str(item.get("command", ""))


def _event_hooks(config: dict[str, Any], event: str, create: bool = False) -> list[dict[str, Any]] | None:
    entries = config["hooks"].get(event)
    if entries is None:
        if not create:
            return None
        entries = []
        config["hooks"][event] = entries
    if not isinstance(entries, list):
        raise ValueError(f"invalid Codex hooks configuration: hooks.{event} must be an array")

    for group in entries:
        if isinstance(group, dict) and group.get("matcher", "") == "" and isinstance(group.get("hooks"), list):
            return group["hooks"]
    if not create:
        return None
    group = {"matcher": "", "hooks": []}
    entries.append(group)
    return group["hooks"]


def installed_events(config: dict[str, Any]) -> list[str]:
    installed = []
    for event in CODEX_EVENTS:
        entries = config.get("hooks", {}).get(event, [])
        if isinstance(entries, list) and any(
            _is_vibeye_hook(item)
            for group in entries if isinstance(group, dict)
            for item in group.get("hooks", []) if isinstance(group.get("hooks"), list)
        ):
            installed.append(event)
    return installed


def _atomic_write(path: Path, config: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    mode = stat.S_IMODE(path.stat().st_mode) if path.exists() else 0o600
    content = json.dumps(config, ensure_ascii=False, indent=2) + "\n"
    fd, temp_name = tempfile.mkstemp(prefix=f".{path.name}.", dir=path.parent)
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as handle:
            handle.write(content)
            handle.flush()
            os.fsync(handle.fileno())
        os.chmod(temp_name, mode)
        os.replace(temp_name, path)
    except BaseException:
        try:
            os.unlink(temp_name)
        except FileNotFoundError:
            pass
        raise


def _backup(path: Path) -> Path | None:
    if not path.exists():
        return None
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    backup = path.with_name(f"{path.name}.vibeye.{stamp}.bak")
    suffix = 1
    while backup.exists():
        backup = path.with_name(f"{path.name}.vibeye.{stamp}.{suffix}.bak")
        suffix += 1
    shutil.copy2(path, backup)
    return backup


def install(project_root: Path, hooks_path: Path | None = None, spool_path: Path | None = None) -> tuple[bool, Path | None]:
    hooks_path = (hooks_path or default_hooks_path()).expanduser()
    spool_path = (spool_path or default_spool_path()).expanduser()
    config = _load_config(hooks_path)
    command = hook_command(project_root, spool_path)
    changed = False
    for event in CODEX_EVENTS:
        hooks = _event_hooks(config, event, create=True)
        assert hooks is not None
        if not any(_is_vibeye_hook(item) for item in hooks):
            hooks.append({"type": "command", "command": command, "timeout": 2})
            changed = True
    backup = _backup(hooks_path) if changed else None
    if changed:
        _atomic_write(hooks_path, config)
    return changed, backup


def uninstall(hooks_path: Path | None = None) -> tuple[bool, Path | None]:
    hooks_path = (hooks_path or default_hooks_path()).expanduser()
    config = _load_config(hooks_path)
    changed = False
    for event in CODEX_EVENTS:
        entries = config["hooks"].get(event, [])
        if not isinstance(entries, list):
            continue
        for group in entries:
            if not isinstance(group, dict) or not isinstance(group.get("hooks"), list):
                continue
            original = group["hooks"]
            group["hooks"] = [item for item in original if not _is_vibeye_hook(item)]
            changed |= len(group["hooks"]) != len(original)
    backup = _backup(hooks_path) if changed else None
    if changed:
        _atomic_write(hooks_path, config)
    return changed, backup


def status(hooks_path: Path | None = None, spool_path: Path | None = None) -> dict[str, Any]:
    hooks_path = (hooks_path or default_hooks_path()).expanduser()
    spool_path = (spool_path or default_spool_path()).expanduser()
    config = _load_config(hooks_path)
    events = installed_events(config)
    return {
        "hooks_path": str(hooks_path),
        "spool_path": str(spool_path),
        "installed_events": events,
        "missing_events": [event for event in CODEX_EVENTS if event not in events],
        "spool_exists": spool_path.exists(),
        "spool_size": spool_path.stat().st_size if spool_path.exists() else 0,
    }
