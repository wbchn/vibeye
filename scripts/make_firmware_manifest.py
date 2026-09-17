#!/usr/bin/env python3
"""Create the OTA manifest consumed by the ESP32 firmware."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("firmware", type=Path)
    parser.add_argument("--version", required=True)
    parser.add_argument("--target", default="esp32-c3-supermini")
    parser.add_argument("--url", default="firmware.bin")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    data = args.firmware.read_bytes()
    payload = {
        "version": args.version,
        "target": args.target,
        "size": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
        "url": args.url,
    }
    args.output.write_text(json.dumps(payload, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
