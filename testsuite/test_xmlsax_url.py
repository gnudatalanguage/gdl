"""Exercise the HTTP transport with an ephemeral local server and no public network."""
from http.server import BaseHTTPRequestHandler, HTTPServer
import os
from socketserver import TCPServer
import subprocess
import sys
from threading import Thread


class LoopbackHTTPServer(HTTPServer):
    def server_bind(self):
        # HTTPServer would call getfqdn() even for a numeric loopback address.
        TCPServer.server_bind(self)
        self.server_name, self.server_port = self.server_address[:2]


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if not self.headers.get("User-Agent", "").startswith("GDL-XMLSAX"):
            self.send_error(403, "Expected the GDL XMLSAX User-Agent")
            return
        if self.path in ("/redirect", "/blocked"):
            self.send_response(302)
            self.send_header("Location", "/ok" if self.path == "/redirect" else "file:///blocked.xml")
            self.end_headers()
            return

        bodies = {
            "/ok": b"<r>" + b"x" * 70000 + "€</r>".encode(),
            "/stop": b"<stop><ignored/></stop>",
            "/raise": b"<raise/>",
            "/destroy": b"<destroy/>",
            "/bad": b"<r></other>",
            "/unfinished": b"<r>",
            "/empty": b"",
            "/partial": b"<r>partial",
        }
        body = bodies.get(self.path, b"<http-error/>")
        self.send_response(200 if self.path in bodies else 404)
        self.send_header("Content-Type", "application/xml")
        self.send_header("Content-Length", str(len(body) + (self.path == "/partial")))
        self.end_headers()
        try:
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            # StopParsing and malformed XML can abort the transfer.
            pass


try:
    server = LoopbackHTTPServer(("127.0.0.1", 0), Handler)
except PermissionError as exc:
    print("Loopback HTTP server unavailable:", exc)
    sys.exit(77)

with server:
    thread = Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        url = f"http://127.0.0.1:{server.server_port}"
        result = subprocess.run(
            [*sys.argv[1:], "-quiet", "-e", f"xmlsax_url_probe, '{url}'"],
            env=dict(os.environ, NO_PROXY="*", no_proxy="*"),
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=35)
    finally:
        server.shutdown()
        thread.join()

if result.returncode or "XMLSAX URL OK" not in result.stdout.splitlines():
    raise RuntimeError(result.stdout)
