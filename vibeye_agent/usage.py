"""Quota providers are optional and isolated from core session collection."""
from __future__ import annotations

from typing import Any, Dict, Protocol


class CodexUsageProvider(Protocol):
    def get_usage(self) -> Dict[str, Any]: ...


class UnavailableCodexUsageProvider:
    def get_usage(self) -> Dict[str, Any]:
        return {"state": "unavailable"}
