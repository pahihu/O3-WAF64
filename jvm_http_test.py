"""Loopback integration test of the original WAF servlet dispatch and HTTP parser."""
import http.client
import re
import socket
import subprocess
import time


def run_http(cmd, cwd, env):
    # Pick a free loopback port using the OS. There is a small race between
    # closing this socket and the JVM binding; a collision fails the test.
    with socket.socket() as reserve:
        reserve.bind(("127.0.0.1", 0))
        port = reserve.getsockname()[1]
    static = b"static file from original WAF response path\x00\xff" * 70000
    (cwd / "server-static.txt").write_bytes(static)
    proc = subprocess.Popen(cmd + [str(port)], cwd=cwd, env=env,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True)
    try:
        until = time.monotonic() + 8
        while True:
            if proc.poll() is not None:
                raise RuntimeError("HTTP JVM exited before readiness")
            try:
                with socket.create_connection(("127.0.0.1", port), timeout=.2):
                    break
            except OSError:
                if time.monotonic() >= until:
                    raise RuntimeError("HTTP JVM did not listen")
                time.sleep(.02)

        def request(method, path, body=None, headers=None, status=200):
            c = http.client.HTTPConnection("127.0.0.1", port, timeout=4)
            try:
                h = {"Connection": "close"}
                h.update(headers or {})
                c.request(method, path, body, h)
                r = c.getresponse()
                data = r.read()
                assert r.status == status, (path, r.status, data)
                if method != "HEAD":
                    assert int(r.getheader("Content-Length")) == len(data), data
                return data
            finally:
                c.close()

        result = request("GET", "/demo?q=hello%20world")
        match = re.fullmatch(rb"session=(\d+);count=1;q=hello world", result)
        assert match, result
        session = match[1].decode()
        result = request("POST", "/demo", "session=" + session + "&q=posted+value",
                         {"Content-Type": "application/x-www-form-urlencoded"})
        assert result == f"session={session};count=2;q=posted value".encode(), result
        result = request("GET", "/demo?session=" + session)
        assert result == f"session={session};count=3".encode(), result
        assert request("GET", "/demo/static") == static
        assert request("HEAD", "/demo/static") == b""
        request("GET", "/missing", status=404)
        keep = http.client.HTTPConnection("127.0.0.1", port, timeout=4)
        try:
            for i in (4, 5):
                keep.request("GET", "/demo?session=" + session)
                r = keep.getresponse()
                assert r.status == 200 and r.read() == f"session={session};count={i}".encode()
        finally:
            keep.close()
        with socket.create_connection(("127.0.0.1", port), timeout=4) as raw:
            raw.sendall(b"GET /demo?q=split HTTP/1.1\r\nHost: local")
            time.sleep(.15)
            raw.sendall(b"host\r\nConnection: close\r\n\r\n")
            response = b""
            while True:
                block = raw.recv(4096)
                if not block:
                    break
                response += block
            assert response.startswith(b"HTTP/1.1 200 ") and response.endswith(b";q=split"), response
        with socket.create_connection(("127.0.0.1", port), timeout=4) as raw:
            raw.sendall(b"GET /demo HTTP/1.1\r\nConnection: close\r\n\r\n")
            response = b""
            while True:
                block = raw.recv(4096)
                if not block:
                    break
                response += block
            assert response.startswith(b"HTTP/1.1 400 "), response
        assert request("GET", "/demo/stop") == b"stopping"
        log, _ = proc.communicate(timeout=5)
        print(log, end="")
        assert proc.returncode == 0 and "O3 JVM HTTP shutdown OK" in log, log
        logs = list(cwd.glob("WebServerLog_*.txt"))
        assert logs and any(b"/demo" in p.read_bytes() for p in logs)
        print("O3 JVM HTTP GET/POST/session/static/HEAD/keepalive/split/404/400/log/shutdown OK")
    except BaseException:
        proc.kill()
        log, _ = proc.communicate(timeout=5)
        print(log, end="")
        raise
