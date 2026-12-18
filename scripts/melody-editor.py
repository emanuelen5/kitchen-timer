#!/usr/bin/env python3
"""Edit the buzzer melodies in a web page.

Starts a local web server for melody-editor.html. The page loads the
melodies from lib/platform-independent/melodies/, a JSON file each, and saving
writes back the files that changed and the C++ code made from them.
"""

import argparse
import json
import sys
import threading
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import melody_source

PROJECT_ROOT = Path(__file__).resolve().parent.parent
PAGE = Path(__file__).resolve().with_name("melody-editor.html")
MAX_BODY = 4 * 1024 * 1024

save_lock = threading.Lock()


class Handler(BaseHTTPRequestHandler):
    server_version = "MelodyEditor/1"

    def log_message(self, format, *args):
        pass  # keep the terminal quiet

    def host_is_local(self):
        # Refuse requests through other host names (DNS rebinding)
        host = (self.headers.get("Host") or "").rsplit(":", 1)[0]
        if host in ("localhost", "127.0.0.1", "[::1]"):
            return True
        self.send_json({"error": "Use http://localhost"}, HTTPStatus.FORBIDDEN)
        return False

    def send_body(self, body, content_type, status=HTTPStatus.OK):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def send_json(self, data, status=HTTPStatus.OK):
        self.send_body(json.dumps(data).encode(), "application/json", status)

    def do_GET(self):
        if not self.host_is_local():
            return
        if self.path in ("/", "/index.html"):
            self.send_body(PAGE.read_bytes(), "text/html; charset=utf-8")
        elif self.path == "/api/project":
            try:
                self.send_json(melody_source.to_json(melody_source.load(PROJECT_ROOT)))
            except melody_source.MelodySourceError as e:
                self.send_json({"error": str(e)}, HTTPStatus.INTERNAL_SERVER_ERROR)
        else:
            self.send_json({"error": "Not found"}, HTTPStatus.NOT_FOUND)

    def do_POST(self):
        if not self.host_is_local():
            return
        # A JSON content type makes browsers ask before other sites can post here
        if self.headers.get_content_type() != "application/json":
            self.send_json({"error": "Expected JSON"}, HTTPStatus.UNSUPPORTED_MEDIA_TYPE)
            return
        length = int(self.headers.get("Content-Length") or 0)
        if length > MAX_BODY:
            self.send_json({"error": "Too large"}, HTTPStatus.REQUEST_ENTITY_TOO_LARGE)
            return
        try:
            request = json.loads(self.rfile.read(length))
            if not isinstance(request, dict) or not isinstance(request.get("groups"), dict):
                raise ValueError("expected {groups: {...}}")
        except ValueError as e:
            self.send_json({"error": f"Bad request: {e}"}, HTTPStatus.BAD_REQUEST)
            return

        try:
            if self.path == "/api/preview":
                self.preview(request)
            elif self.path == "/api/save":
                with save_lock:
                    self.save(request)
            else:
                self.send_json({"error": "Not found"}, HTTPStatus.NOT_FOUND)
        except melody_source.MelodySourceError as e:
            self.send_json({"error": str(e)}, HTTPStatus.INTERNAL_SERVER_ERROR)

    def preview(self, request):
        source = melody_source.load(PROJECT_ROOT)
        response = {"ok": True, "version": source.version, "errors": []}
        try:
            changes = melody_source.apply(source, request["groups"])
            response["diff"] = melody_source.diff(source, changes)
        except melody_source.ValidationError as e:
            response.update(ok=False, errors=e.errors, diff="")
        selected = request.get("selected")
        if isinstance(selected, dict) and isinstance(selected.get("notes"), list):
            notes = []
            for n in selected["notes"]:
                if isinstance(n, list) and len(n) == 2 and isinstance(n[1], int):
                    tone = melody_source.parse_tone(n[0], source.tones)
                    if tone is not None:
                        notes.append((tone, n[1]))
            bpm = selected.get("bpm")
            bpm = bpm if isinstance(bpm, int) else melody_source.DEFAULT_BPM
            response["code"] = melody_source.generate_file(bpm, notes)
        self.send_json(response)

    def save(self, request):
        source = melody_source.load(PROJECT_ROOT)
        if request.get("version") != source.version:
            self.send_json(
                {"error": "The melody files changed on disk since the editor loaded them. Reload first."},
                HTTPStatus.CONFLICT,
            )
            return
        try:
            changes = melody_source.apply(source, request["groups"])
        except melody_source.ValidationError as e:
            self.send_json({"error": "Cannot save", "errors": e.errors}, HTTPStatus.UNPROCESSABLE_ENTITY)
            return
        written, deleted = melody_source.write(source, changes)
        if written:
            print("Wrote " + ", ".join(written))
        if deleted:
            print("Deleted " + ", ".join(deleted))
        project = melody_source.to_json(melody_source.load(PROJECT_ROOT))
        self.send_json({"ok": True, "written": written, "deleted": deleted, "project": project})


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--port", type=int, default=8765, help="Port to listen on (default: 8765)")
    args = parser.parse_args()

    try:
        melody_source.load(PROJECT_ROOT)
    except melody_source.MelodySourceError as e:
        print(f"Error: {e}", file=sys.stderr)
        sys.exit(1)

    try:
        server = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    except OSError as e:
        print(f"Error: cannot listen on port {args.port} ({e.strerror}). Try --port.", file=sys.stderr)
        sys.exit(1)
    print(f"Melody editor: http://localhost:{args.port}/  (Ctrl+C to stop)")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print()


if __name__ == "__main__":
    main()
