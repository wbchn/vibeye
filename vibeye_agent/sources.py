import glob
import os
import re
from typing import Any, Dict, Optional


def _jsonl_paths(value):
    """Expand a session directory, file, or glob recursively."""
    if not value:
        return []
    path = os.path.expanduser(str(value))
    if os.path.isfile(path):
        return [path]
    if os.path.isdir(path):
        path = os.path.join(path, "**", "*.jsonl")
    return glob.glob(path, recursive=True)


_USAGE_FIELDS = ("input_tokens", "cached_input_tokens", "cache_write_input_tokens", "output_tokens", "reasoning_output_tokens", "total_tokens")


def _number(value: Any) -> Optional[int]:
    return value if isinstance(value, int) and not isinstance(value, bool) else None


def _usage(value: Any) -> Dict[str, int]:
    if not isinstance(value, dict):
        return {}
    return {key: number for key in _USAGE_FIELDS if (number := _number(value.get(key))) is not None}


def _session_metrics(payload: Dict[str, Any]) -> Dict[str, Any]:
    """Extract optional Codex token usage and TTFT from an event payload."""
    metrics: Dict[str, Any] = {}
    info = payload.get("info")
    if isinstance(info, dict):
        if usage := _usage(info.get("total_token_usage")):
            metrics["usage"] = usage
        if usage := _usage(info.get("last_token_usage")):
            metrics["last_usage"] = usage
        if (context_window := _number(info.get("model_context_window"))) is not None:
            metrics["context_window"] = context_window
    if (ttft_ms := _number(payload.get("time_to_first_token_ms"))) is not None:
        metrics["ttft_ms"] = ttft_ms
    if (duration_ms := _number(payload.get("duration_ms"))) is not None:
        metrics["turn_duration_ms"] = duration_ms
    return metrics


_INTERNAL_CONTEXT_TAGS = {"environment_context", "codex_apps_open_page", "external_codex_apps_open_page"}


def _user_visible_text(text: str) -> str:
    """Remove leading Codex context wrappers before extracting a user title."""
    stripped = text.lstrip()
    if stripped.startswith("<recommended_plugins>"):
        return ""
    while stripped.startswith("<"):
        match = re.match(r"<([A-Za-z][A-Za-z0-9_-]*)>", stripped)
        if not match:
            break
        tag = match.group(1)
        if tag not in _INTERNAL_CONTEXT_TAGS and not tag.endswith("_instructions"):
            break
        closing = f"</{tag}>"
        end = stripped.find(closing, match.end())
        if end < 0:
            # A standalone injected marker can arrive without its payload.
            return ""
        stripped = stripped[end + len(closing):].lstrip()
    if stripped.startswith(("# AGENTS.md instructions", "The following is the Codex agent history")):
        return ""
    return stripped
