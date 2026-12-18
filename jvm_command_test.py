"""Exercise the headless interpreter launcher against the original app."""
import http.client
from pathlib import Path
import shutil
import socket
import subprocess
import tempfile
import time


def run_command(cmd, app, env):
    with tempfile.TemporaryDirectory(prefix="o3-jvm-command-") as directory:
        work = Path(directory)
        with socket.socket() as reserve:
            reserve.bind(("127.0.0.1", 0))
            port = reserve.getsockname()[1]
        shutil.copytree(app, work / "App")
        (work / "Config.txt").write_text(
            f"AppStartup.httpPort {port}\nAppStartup.httpPortMax {port}\n",
            encoding="ascii")
        bad = subprocess.run(cmd + ["AppStartup.Run(TRUE)"], cwd=work, env=env,
                             capture_output=True, text=True, timeout=10)
        assert bad.returncode == 26 and "incompatible parameter list" in bad.stderr, bad
        long = subprocess.run(cmd + [" " * 8192], cwd=work, env=env,
                              capture_output=True, text=True, timeout=10)
        assert long.returncode == 2 and "command too long" in long.stderr, long
        with (work / "command.log").open("w+") as log:
            proc = subprocess.Popen(
                cmd + ["O3bbStartup.ConfigStd; AppStartup.Run(3)"],
                cwd=work, env=env, stdout=log, stderr=subprocess.STDOUT)
            try:
                until = time.monotonic() + 8
                while True:
                    con = http.client.HTTPConnection("127.0.0.1", port, timeout=1)
                    try:
                        con.request("GET", "/")
                        result = con.getresponse()
                        assert result.status == 200
                        assert b"Web-Application-Framework" in result.read()
                        break
                    except OSError:
                        if proc.poll() is not None or time.monotonic() >= until:
                            raise
                        time.sleep(.025)
                    finally:
                        con.close()
                assert proc.wait(timeout=10) == 0
            except BaseException:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait(timeout=5)
                log.seek(0)
                print(log.read(), end="")
                raise
    print("O3 JVM command launcher startup, HTTP and exit status OK")
