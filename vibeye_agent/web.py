import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread

INDEX = (Path(__file__).resolve().parent.parent / "web" / "index.html").read_bytes()

def start_debug_server(monitor, cfg):
    host = cfg.get("host", "127.0.0.1")
    port = int(cfg.get("port", 8765))
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, fmt, *args): pass
        def send_json(self, payload):
            body = json.dumps(payload, ensure_ascii=False, separators=(",", ":")).encode()
            self.send_response(200); self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Cache-Control", "no-store"); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
        def do_GET(self):
            if self.path == "/":
                self.send_response(200); self.send_header("Content-Type", "text/html; charset=utf-8"); self.send_header("Content-Length", str(len(INDEX))); self.end_headers(); self.wfile.write(INDEX); return
            if self.path in ("/api/state", "/api/v2/state"):
                self.send_json(monitor.debug_state()); return
            if self.path == "/api/v2/diagnostics":
                self.send_json(monitor.diagnostics()); return
            if self.path == "/healthz":
                self.send_json({"ok": True, "schema": 2, "revision": monitor.revision}); return
            self.send_error(404)
    print(f"listen on {host}:{port}")
    server = ThreadingHTTPServer((host, port), Handler)
    Thread(target=server.serve_forever, daemon=True).start()
    return server
