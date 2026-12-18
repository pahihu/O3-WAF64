"""Exercise the original WAF dispatcher and client against loopback servers."""
from contextlib import contextmanager, ExitStack
import http.client
import socket
import socketserver
import subprocess
import threading
import time


class Upstream(socketserver.StreamRequestHandler):
    def handle(self):
        request_line = self.rfile.readline().split()
        if len(request_line) < 2:
            return
        path = request_line[1]
        while self.rfile.readline() not in (b"\r\n", b"\n", b""):
            pass
        if path == b"/slow":
            time.sleep(2)
        elif path == b"/close":
            self.wfile.write(b"HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nwhole reply")
        elif path == b"/chunk":
            self.wfile.write(b"HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n0\r\n\r\n")
        # /drop closes before writing a status line.


def reserve_ports(count):
    with ExitStack() as stack:
        sockets = [stack.enter_context(socket.socket()) for _ in range(count)]
        for sock in sockets:
            sock.bind(("127.0.0.1", 0))
        return [sock.getsockname()[1] for sock in sockets]


@contextmanager
def process(cmd, cwd, env, log_name, ready):
    with (cwd / log_name).open("w+") as log:
        proc = subprocess.Popen(cmd, cwd=cwd, env=env, stdout=log, stderr=subprocess.STDOUT)
        try:
            until = time.monotonic() + 8
            while ready not in (cwd / log_name).read_text():
                if proc.poll() is not None or time.monotonic() >= until:
                    raise RuntimeError("Dispatcher test process failed to start")
                time.sleep(.025)
            yield proc
        except BaseException:
            log.seek(0)
            print(log.read(), end="")
            raise
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()


def request(port, path, *, method="GET", body=None, source="127.0.0.1", status=200):
    connection = http.client.HTTPConnection("127.0.0.1", port, timeout=4,
                                            source_address=(source, 0))
    try:
        connection.request(method, path, body=body, headers={"Connection": "close"})
        response = connection.getresponse()
        data = response.read()
        assert response.status == status, (path, response.status, data[:300])
        return data
    finally:
        connection.close()


def extra_addresses_available():
    try:
        with socket.socket() as sock:
            sock.bind(("127.0.0.2", 0))
        with socket.socket() as sock:
            sock.bind(("127.0.0.3", 0))
        return True
    except OSError:
        return False


def run_dispatch(cmd, cwd, env):
    with socketserver.ThreadingTCPServer(("127.0.0.1", 0), Upstream) as raw:
        front, first, second, standalone = reserve_ports(4)
        raw.daemon_threads = True
        thread = threading.Thread(target=raw.serve_forever)
        thread.start()
        raw_port = raw.server_address[1]
        try:
            fixture = cmd + list(map(str, (front, first, second, raw_port)))
            with process(fixture, cwd, env, "dispatch-smoke.log",
                         "O3 JVM dispatcher test ready") as proc:
                request(front, "/demo/", status=503)
                request(first, "/demo/enable")
                assert request(front, "/demo/") == b"A"
                if extra_addresses_available():
                    assert request(front, "/demo/", source="127.0.0.2") == b"B"
                    assert request(front, "/demo/", source="127.0.0.3") == b"A"
                    assert request(front, "/demo/", source="127.0.0.2") == b"B"
                    request(second, "/demo/expire")
                    assert request(front, "/demo/") == b"A"

                # Keep the downstream connection through a HEAD and GET.
                conn = http.client.HTTPConnection("127.0.0.1", front, timeout=4)
                try:
                    conn.request("HEAD", "/demo/")
                    response = conn.getresponse()
                    assert (response.status, response.getheader("Content-Length"),
                            response.read()) == (200, "1", b"")
                    conn.request("GET", "/demo/")
                    response = conn.getresponse()
                    assert (response.status, response.read()) == (200, b"A")
                finally:
                    conn.close()

                # Both requests arrive in a single socket write.
                with socket.create_connection(("127.0.0.1", front), timeout=4) as sock:
                    sock.sendall(b"GET /demo/ HTTP/1.1\r\nHost: local\r\n\r\n"
                                 b"GET /demo/ HTTP/1.1\r\nHost: local\r\nConnection: close\r\n\r\n")
                    with sock.makefile("rb") as stream:
                        responses = stream.read()
                    assert responses.count(b"HTTP/1.1 200 ") == 2, responses
                    assert b"\r\n\r\nAHTTP/1.1" in responses and responses.endswith(b"\r\n\r\nA")

                binary = bytes(range(256)) * 600
                assert request(front, "/demo/echo", method="POST", body=binary) == binary
                until = time.monotonic() + 4
                while request(second, "/demo/status") != b"6":
                    assert time.monotonic() < until, "outbound client callbacks incomplete"
                    time.sleep(.05)
                request(second, "/demo/lose-a")
                request(front, "/demo/", status=502)
                request(second, "/demo/stall")
                request(front, "/slow", status=504)
                request(second, "/demo/stop")
                assert proc.wait(timeout=5) == 0
                assert "O3 JVM dispatcher test stopped" in (cwd / "dispatch-smoke.log").read_text()

            launch = cmd[:-1] + ["CP.O3bbDispatcher.O3bbDispatcher", str(standalone),
                                 "127.0.0.1", str(raw_port)]
            with process(launch, cwd, env, "dispatch-launcher.log", "O3 JVM dispatcher ready"):
                assert request(standalone, "/close") == b"whole reply"
        finally:
            raw.shutdown()
            thread.join(timeout=3)
    print("O3 JVM dispatcher forwarding, affinity, HTTP framing, errors and client callbacks OK")
