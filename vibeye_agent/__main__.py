import argparse, json, logging
from .daemon import Monitor
from .mqtt_out import Publisher
from .web import start_debug_server

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--config", default="config.example.json")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--once", action="store_true")
    args = ap.parse_args()
    with open(args.config, encoding="utf-8") as f: cfg = json.load(f)
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    monitor = Monitor(cfg, Publisher(cfg.get("mqtt", {}), args.dry_run))
    debug = cfg.get("debug", {})
    if debug.get("enabled", True):
        start_debug_server(monitor, debug)
        logging.info("debug page: http://%s:%s/", debug.get("host", "127.0.0.1"), debug.get("port", 8765))
    monitor.run(args.once)
if __name__ == "__main__": main()
