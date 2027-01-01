"""Run a command with a private HTTP server, so that network tests need no public host.

usage: with_http_server.py COMMAND [ARGUMENT...]

The server listens on the loopback interface, on a port chosen by the system.
COMMAND finds its address in the environment variable GDL_TEST_HTTP_URL. It
starts in a private directory, which is removed at the end; IDL_TMPDIR names the
same directory. The exit status of COMMAND is passed on, but an error in the
server is always a failure, also if COMMAND has ended before. ctest uses this script; to run a test by hand, go to
the build directory and use for example

    ctest -V -R test_idlneturl

With IDL, in the directory testsuite:

    IDL_PATH="$PWD:<IDL_DEFAULT>" python3 with_http_server.py idl -e test_idlneturl
"""
from http.server import BaseHTTPRequestHandler, HTTPServer
import os
from pathlib import Path
import shutil
import signal
from socketserver import TCPServer, ThreadingMixIn
import subprocess
import sys
from tempfile import TemporaryDirectory
from threading import Thread
import time

TEXT = "text/plain"
XML = "application/xml"
BINARY = "application/octet-stream"

PAGES = {
    "/idlneturl4gdl.txt": (TEXT, b"AC 22 Feb 2017\n"),
    "/bytes": (BINARY, bytes(range(256))),
    "/empty": (TEXT, b""),
    "/lines": (TEXT, b"one\ntwo\n1 rest of the line\n2 3\n4 5\nlast"),
    "/records": (BINARY, b"41\nnext\n" + bytes(range(256)) * 40 + b"last\n42\rend\r\n"),
    "/xmlsax/ok": (XML, b"<r>" + b"x" * 70000 + "€</r>".encode()),
    "/xmlsax/stop": (XML, b"<stop><ignored/></stop>"),
    "/xmlsax/raise": (XML, b"<raise/>"),
    "/xmlsax/destroy": (XML, b"<destroy/>"),
    "/xmlsax/bad": (XML, b"<r></other>"),
    "/xmlsax/unfinished": (XML, b"<r>"),
    "/xmlsax/empty": (XML, b""),
    "/xmlsax/partial": (XML, b"<r>partial"),
}
# The page /steps. The server sends a step after it got a line from the client, and
# waits before each part. So the client always has to wait for the data. The LF at the
# start of the second step belongs to the CR before it.
PAUSE = 0.3  # seconds
LIMIT = 10  # seconds to wait for open connections at the end
STEPS = (
    (b"7\r",),
    (b"\n4", b"2 rest\r", b"\n"),
    (b"ne", b"xt\r", b"\n"),
    (b"\n" + bytes(range(100)), bytes(range(100, 255))),
    (b"",),  # only wait, and close the connection
)
REDIRECTS = {
    "/redirect": "/idlneturl4gdl.txt",
    "/xmlsax/redirect": "/xmlsax/ok",
    "/xmlsax/blocked": "file:///blocked.xml",
}


class LoopbackHTTPServer(ThreadingMixIn, HTTPServer):
    failed = False

    def __init__(self, *arguments):
        super().__init__(*arguments)
        self.connections = []

    def server_bind(self):
        # HTTPServer would call getfqdn() even for a numeric loopback address.
        TCPServer.server_bind(self)
        self.server_name, self.server_port = self.server_address[:2]

    def process_request(self, request, client_address):
        # Daemon threads do not block the end, but ThreadingMixIn could not wait for them.
        thread = Thread(target=self.process_request_thread, args=(request, client_address), daemon=True)
        self.connections.append(thread)
        thread.start()

    def finish_connections(self):
        """Wait for errors that come after the end of the client."""
        end = time.monotonic() + LIMIT
        for thread in self.connections:
            thread.join(max(0, end - time.monotonic()))
        if any(thread.is_alive() for thread in self.connections):
            self.failed = True
            print("A connection is still open", file=sys.stderr)

    def handle_error(self, request, client_address):
        self.failed = True
        super().handle_error(request, client_address)


class Handler(BaseHTTPRequestHandler):
    timeout = 20  # seconds to wait for the client

    def log_error(self, *arguments):
        # A timeout and a request that is not valid do not reach handle_error().
        self.server.failed = True
        super().log_error(*arguments)

    def send_headers(self, status, content_type, length):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(length))
        self.end_headers()

    def reply(self, status, content_type, body, missing=0):
        """Send a page. The announced length includes the missing bytes."""
        try:
            self.send_headers(status, content_type, len(body) + missing)
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            # The client can abort the transfer, as StopParsing does.
            pass

    def reply_in_steps(self):
        time.sleep(PAUSE)
        self.send_headers(200, BINARY, sum(len(part) for step in STEPS for part in step))
        for step in STEPS:
            if not self.rfile.readline():
                raise EOFError("The client did not ask for the next step")
            for part in step:
                time.sleep(PAUSE)
                self.wfile.write(part)

    def do_GET(self):
        path = self.path.split("?")[0]
        if path.startswith("/xmlsax/") and not self.headers.get("User-Agent", "").startswith("GDL-XMLSAX"):
            self.send_error(403, "Expected the GDL XMLSAX User-Agent")
        elif path in REDIRECTS:
            self.send_response(302)
            self.send_header("Location", REDIRECTS[path])
            self.end_headers()
        elif path == "/request":
            # Show the client what it sent.
            headers = "".join(f"{name}: {value}\n" for name, value in self.headers.items())
            self.reply(200, TEXT, f"{self.command} {self.path}\n{headers}".encode())
        elif path == "/steps":
            self.reply_in_steps()
        elif path in PAGES:
            self.reply(200, *PAGES[path], missing=int(path == "/xmlsax/partial"))
        else:
            self.reply(404, XML, b"<http-error/>")

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        self.reply(200, TEXT, b"POST " + body)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    program = shutil.which(sys.argv[1])
    if program is None:
        sys.exit(f"{sys.argv[1]}: command not found")
    command = [os.path.abspath(program)] + sys.argv[2:]
    # End as after an error: stop COMMAND and remove the directory.
    signal.signal(signal.SIGTERM, lambda number, frame: sys.exit(128 + number))
    if sys.stdin.isatty():
        # Ctrl-C interrupts what COMMAND is doing, as without this script.
        signal.signal(signal.SIGINT, lambda number, frame: None)
    try:
        server = LoopbackHTTPServer(("127.0.0.1", 0), Handler)
    except PermissionError as exc:
        print("Loopback HTTP server unavailable:", exc)
        sys.exit(77)

    # The blanks in the name show us missing quotes.
    with server, TemporaryDirectory(prefix="gdl http ") as directory:
        # Without this file curl would read the .curlrc of the user.
        Path(directory, ".curlrc").touch()
        env = dict(os.environ, GDL_TEST_HTTP_URL=f"http://127.0.0.1:{server.server_port}",
                   IDL_TMPDIR=directory, CURL_HOME=directory, NO_PROXY="*", no_proxy="*")
        thread = Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            status = subprocess.call(command, env=env, cwd=directory)
        finally:
            server.shutdown()
            thread.join()
        server.finish_connections()
    if server.failed:
        sys.exit("Error in the HTTP server")
    # A command killed by signal N ends with status 128+N, as in a shell.
    sys.exit(status if status >= 0 else 128 - status)


if __name__ == "__main__":
    main()
