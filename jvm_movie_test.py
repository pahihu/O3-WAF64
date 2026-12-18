"""Exercise the original movie application against disposable on-disk data."""
from contextlib import contextmanager
import base64
import http.client
from pathlib import Path
import re
import shutil
import socket
import subprocess
import tempfile
import time
from urllib.parse import urlencode


@contextmanager
def movie_server(cmd, work, env):
    # A finite run gives the server its normal shutdown path on every OS.
    with (work / "server.log").open("w+") as log:
        proc = subprocess.Popen(cmd + ["6"], cwd=work, env=env,
                                stdout=log, stderr=subprocess.STDOUT)
        try:
            until = time.monotonic() + 8
            while "O3 JVM movie application ready" not in (work / "server.log").read_text():
                if proc.poll() is not None or time.monotonic() >= until:
                    raise RuntimeError("Movie application failed to start")
                time.sleep(.025)
            yield
            assert proc.wait(timeout=10) == 0
            assert "O3 JVM movie application stopped" in (work / "server.log").read_text()
        except BaseException:
            if proc.poll() is None:
                proc.kill()
                proc.wait(timeout=5)
            log.seek(0)
            print(log.read(), end="")
            raise


def run_movie(cmd, app, env, jdbc_url=None):
    with tempfile.TemporaryDirectory(prefix="o3-jvm-movie-") as directory:
        work = Path(directory)
        shutil.copytree(app, work / "App",
                        ignore=shutil.ignore_patterns("Objects") if jdbc_url else None)
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1", 0))
            port = reserve.getsockname()[1]
        # Verify file order, dispatch of both command spellings, and the
        # original App/ConfigPost.txt command.
        (work / "ConfigPre.txt").write_text(
            "# startup regression\nO3baseLog.log.level 3\n"
            "'AppStartup.httpAddr' \"127.0.0.1\"\n"
            "O3stdLog.LogfileStart()\n", encoding="ascii")
        config = (f"O3stdLog.LogfileStop\nAppStartup.httpPort {port}\n"
                  f"AppStartup.httpPortMax {port}")
        if jdbc_url:
            config += f"\nAppStartup.jdbcUrl '{jdbc_url}'"
        (work / "Config.txt").write_text(config, encoding="ascii")
        password = env["O3_WAF_ADMIN_PASSWORD"] if jdbc_url else "Admin"
        admin = "Basic " + base64.b64encode(("Admin:" + password).encode()).decode("ascii")

        def request(path, data=None, *, auth=admin, status=200):
            headers = {"Connection": "close", "Accept-Language": "en"}
            if auth is not None:
                headers["Authorization"] = auth
            if data is not None:
                headers["Content-Type"] = "application/x-www-form-urlencoded"
            connection = http.client.HTTPConnection("127.0.0.1", port, timeout=4)
            try:
                connection.request("GET" if data is None else "POST", path,
                                   None if data is None else urlencode(data), headers)
                result = connection.getresponse()
                body = result.read()
                assert result.status == status, (path, result.status, body[:300])
                if status == 401:
                    assert result.getheader("WWW-Authenticate").startswith("Basic ")
                return body
            finally:
                connection.close()

        def session(page):
            match = re.search(rb'name="session" value="([0-9]+)"', page)
            assert match, page
            return match[1].decode("ascii")

        def edit(pk, title, genre):
            path = f"/movie/m/e/{pk}"
            token = session(request(path))
            return request(path + "/q", {"session": token, "c-e-title": title,
                           "c-e-year": "2026", "c-e-genre": genre, "c-save": "Save"})

        def search(title):
            return request("/movie/m/s/q", {"c-title": title, "c-ok": "Ok"})

        title = "JVM movie test"
        revised = "JVM movie revised"
        with movie_server(cmd, work, env):
            assert b"Web-Application-Framework" in request("/", auth=None)
            assert request("/docs/app.css", auth=None) == (work / "App/HtDocs/app.css").read_bytes()
            request("/login", auth=None, status=401)
            request("/login", auth="Basic QWRtaW46d3Jvbmc=", status=401)
            request("/movie/m/e/0/q", {"c-e-title": "Unauthorized", "c-save": "Save"},
                    auth=None, status=401)
            for path, marker in (("/login", b"Main-Menu"), ("/menu", b"Main-Menu"),
                                 ("/movie", b"Movie - Search"), ("/movie/g", b"Genre"),
                                 ("/sys", b"Sys-Admin"), ("/user", b"User")):
                assert marker in request(path), path
            genres = ("1", "3")
            if jdbc_url:
                # The SQL store starts empty. Create reference objects
                # through the original forms, then discover their keys.
                names = ("JDBC drama", "JDBC comedy")
                for name in names:
                    token = session(request("/movie/g/e/0"))
                    result = request("/movie/g/e/0/q", {"session": token,
                                     "c-e-name": name, "c-save": "Save"})
                    assert b'class="status ok">Saved' in result, result
                listing = request("/movie/g")
                keys = [re.search(rb'/movie/g/e/([0-9]+)\?session=[0-9]+">' +
                                  name.encode() + rb"</a>", listing) for name in names]
                assert all(keys), listing
                genres = tuple(match[1].decode("ascii") for match in keys)
                assert b">Director's cut</a>" not in search("Director's cut")
            else:
                assert b"Findet Nemo" in request("/movie/m/e/2")
            assert b'class="status ok">Saved' in edit(0, title, genres[0])
            found = re.search(rb'/movie/movie/e/([0-9]+)\?session=[0-9]+">' +
                              title.encode() + rb"</a>", search(title))
            assert found, "new movie missing from search results"
            pk = int(found[1])
            assert pk > (0 if jdbc_url else 5)
            assert b'value="JVM movie test"' in request(f"/movie/m/e/{pk}")

        with movie_server(cmd, work, env):
            assert b'value="JVM movie test"' in request(f"/movie/m/e/{pk}")
            assert b'class="status ok">Saved' in edit(pk, revised, genres[1])
            page = request(f"/movie/m/e/{pk}")
            assert b'value="JVM movie revised"' in page
            assert re.search(rb'name="c-e-genre"[^>]+checked="checked"[^>]+value="' +
                             genres[1].encode("ascii") + rb'"', page)
            assert b">JVM movie test</a>" not in search(title)

        with movie_server(cmd, work, env):
            path = f"/movie/m/e/{pk}"
            page = request(path)
            assert b'value="JVM movie revised"' in page
            assert b">JVM movie revised</a>" in search(revised)
            delete = {"session": session(page), "c-e-title": revised, "c-e-year": "2026",
                      "c-e-genre": genres[1], "c-delete": "Delete"}
            confirmation = request(path + "/q", delete)
            assert b'name="c-forceDel" value="1"' in confirmation
            assert b">JVM movie revised</a>" in search(revised)
            delete["c-forceDel"] = "1"
            assert b'class="status warn">Deleted' in request(path + "/q", delete)
            assert b">JVM movie revised</a>" not in search(revised)

        with movie_server(cmd, work, env):
            assert b">JVM movie revised</a>" not in search(revised)
            if not jdbc_url:
                assert b"Findet Nemo" in request("/movie/m/e/2")
            request("/login", auth=None, status=401)
        objects = work / "App/Objects"
        if jdbc_url:
            assert not objects.exists()
        else:
            assert not list(objects.glob("*.input"))
            assert revised.encode() not in (objects / "AppMovies.Movie.txt").read_bytes()
        assert any(b"/movie/m/e/" in log.read_bytes() for log in work.glob("WebServerLog_*.txt"))
        backend = "JDBC" if jdbc_url else "files"
        print(f"O3 JVM original movie HTTP, authentication, CRUD and restart persistence OK ({backend})")
