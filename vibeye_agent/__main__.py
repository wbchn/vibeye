import argparse
import json
import logging
from pathlib import Path

from .daemon import Monitor
from .hooks import install as install_hooks
from .hooks import status as hook_status
from .hooks import uninstall as uninstall_hooks
from .mqtt_out import Publisher
from .web import start_debug_server


def _hook_parser(subparsers):
    hooks = subparsers.add_parser("hooks", help="manage Codex hooks")
    hooks.add_argument("action", choices=("install", "status", "uninstall"))
    hooks.add_argument("--hooks-path", type=Path, help="override ~/.codex/hooks.json")
    hooks.add_argument("--spool-path", type=Path, help="override ~/.vibeye/events.jsonl")
    hooks.add_argument("--hook-script", type=Path, help="override hook adapter path")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--config", default="config.example.json")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--once", action="store_true")
    subparsers = ap.add_subparsers(dest="command")
    _hook_parser(subparsers)
    args = ap.parse_args()

    if args.command == "hooks":
        if args.action == "install":
            changed, backup = install_hooks(Path(__file__).resolve().parent.parent, args.hooks_path, args.spool_path, args.hook_script)
            print(json.dumps({"changed": changed, "backup": str(backup) if backup else None, **hook_status(args.hooks_path, args.spool_path)}, ensure_ascii=False))
        elif args.action == "uninstall":
            changed, backup = uninstall_hooks(args.hooks_path)
            print(json.dumps({"changed": changed, "backup": str(backup) if backup else None, **hook_status(args.hooks_path, args.spool_path)}, ensure_ascii=False))
        else:
            print(json.dumps(hook_status(args.hooks_path, args.spool_path), ensure_ascii=False))
        return

    with open(args.config, encoding="utf-8") as f:
        cfg = json.load(f)
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    host_id = str(cfg.get("host_id") or cfg.get("device_id") or "host")
    monitor = Monitor(cfg, Publisher(cfg.get("mqtt", {}), host_id, args.dry_run))
    debug = cfg.get("debug", {})
    if not args.once and debug.get("enabled", True):
        server = start_debug_server(monitor, debug)
        logging.info("debug page: http://%s:%s/", debug.get("host", "127.0.0.1"), server.server_port)
    monitor.run(args.once)


if __name__ == "__main__":
    main()
