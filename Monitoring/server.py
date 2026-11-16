"""Local read-only dashboard and JSON Server-Sent Events. Python standard library only."""
import argparse
import json
import os
import sys
import time
from pathlib import Path
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ASSETS = Path(__file__).resolve().parent


def data_root():
    if os.name == "nt":
        return Path(os.environ.get("LOCALAPPDATA") or Path.home())
    if os.environ.get("XDG_DATA_HOME"):
        return Path(os.environ["XDG_DATA_HOME"])
    if sys.platform == "darwin":
        return Path.home() / "Library" / "Application Support"
    return Path.home() / ".local" / "share"


def latest(directory):
    candidates = []
    for path in directory.glob("world_*.json"):
        try:
            candidates.append((path.stat().st_mtime_ns, path))
        except OSError:
            pass
    for _, path in sorted(candidates, reverse=True):
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
            if data.get("schema_version") == 1 and data.get("event") == "world_snapshot":
                return data
        except (OSError, ValueError, AttributeError):
            continue
    return None


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        route = self.path.split("?", 1)[0]
        if route == "/events":
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream; charset=utf-8")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            previous = None
            try:
                while True:
                    snapshot = latest(self.server.directory)
                    message = {
                        "event": "monitor_status",
                        "connected": snapshot is not None
                        and time.time() * 1000 - snapshot["timestamp_ms"] < 5000,
                        "snapshot": snapshot,
                    }
                    payload = json.dumps(message, ensure_ascii=False, separators=(",", ":"))
                    if payload != previous:
                        self.wfile.write(("data: " + payload + "\n\n").encode("utf-8"))
                        previous = payload
                    else:
                        self.wfile.write(b": heartbeat\n\n")
                    self.wfile.flush()
                    time.sleep(1)
            except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
                pass
            return
        if route == "/snapshot":
            snapshot = latest(self.server.directory)
            body = json.dumps(snapshot, ensure_ascii=False).encode("utf-8")
            self.respond(200 if snapshot else 503, "application/json; charset=utf-8", body)
            return
        if route in ("/", "/index.html"):
            self.respond(200, "text/html; charset=utf-8", (ASSETS / "index.html").read_bytes())
            return
        self.send_error(404)

    def respond(self, status, content_type, body):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_):
        pass


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--directory", type=Path,
                        default=data_root() / "Game_SE" / "Monitor")
    args = parser.parse_args()
    server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    server.daemon_threads = True
    server.directory = args.directory
    print(f"Game_SE monitor: http://127.0.0.1:{args.port}")
    print(f"JSON source: {args.directory}")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
