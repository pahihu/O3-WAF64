#!/usr/bin/env python3
"""Exercise the actual native WAF server; run from the BlackBox installation.
Uses a disposable work tree to avoid changing sample or user data.
The default demo port 8000 must be free.
"""
import base64, email.utils, http.client, os, pathlib, shutil, socket, subprocess, sys, tempfile, time
root = pathlib.Path(sys.argv[1] if len(sys.argv)>1 else '.').resolve()
# Confirm the fixed test port is not occupied before starting the demo.
with socket.socket() as check:
    check.bind(('127.0.0.1',8000))
windows = os.name == 'nt'
macos = sys.platform == 'darwin'
if macos and len(sys.argv) != 3:
    raise SystemExit('Usage (macOS): http-check.py WORKSPACE /path/to/bbcp-command.macho')
with tempfile.TemporaryDirectory(prefix='waf-http-') as name:
    work = pathlib.Path(name)
    if windows:
        # WinFiles anchors the installation to the executable's directory.
        shutil.copytree(root,work,dirs_exist_ok=True)
        executable = work/'BlackBoxInterp.exe'
        env = dict(os.environ)
    elif macos:
        shutil.copytree(root,work,dirs_exist_ok=True)
        executable = pathlib.Path(sys.argv[2]).resolve()
        env = dict(os.environ)
        witness = work/'O3bbHttpCheck.cp'
        if witness.exists(): raise RuntimeError('existing O3bbHttpCheck.cp')
        shutil.copy2(pathlib.Path(__file__).parent/'Mac/O3bbHttpCheck.cp',witness)
        subprocess.run([str(executable),'compile-compat',witness.name],cwd=work,env=env,check=True)
    else:
        for sub in ('App','O3base','O3host','O3std','O3app','O3bb'):
            shutil.copytree(root/sub,work/sub)
        executable = root/'blackboxInterpLinux'
        env = dict(os.environ, BB_STANDARD_DIR=str(root), BB_USE_DIR=str(work))
    log = work/'server.log'
    with log.open('wb') as out:
        proc = subprocess.Popen([str(executable), 'O3bbHttpCheck', 'Run'] if macos else [str(executable)],cwd=work,env=env,stdin=subprocess.PIPE,stdout=out,stderr=subprocess.STDOUT)
        try:
            if not macos: proc.stdin.write(b'AppStartup.ServeFor(12)\n')
            proc.stdin.close()
            def get(path, auth=False):
                conn = http.client.HTTPConnection('127.0.0.1',8000,timeout=4)
                headers = {'Connection':'close'}
                if auth: headers['Authorization'] = 'Basic '+base64.b64encode(b'Admin:Admin').decode()
                conn.request('GET',path,headers=headers)
                res=conn.getresponse(); result=res.status,dict(res.getheaders()),res.read()
                conn.close(); return result
            for _ in range(100):
                if proc.poll() is not None: raise RuntimeError('server exited')
                try:
                    status, headers, body=get('/')
                    break
                except OSError: time.sleep(.1)
            else: raise RuntimeError('server not listening')
            assert status==200 and b'Web-Application-Framework' in body
            print('GET / -> 200, WAF start page')
            for path in ('app.css','favicon.ico','default.css'):
                status, headers, body=get('/docs/'+path)
                file=work/'App/HtDocs'/path
                assert status==200 and body==file.read_bytes()
                assert int(email.utils.parsedate_to_datetime(headers['Last-Modified']).timestamp())==int(file.stat().st_mtime)
                print('GET /docs/'+path+' -> 200, exact bytes and UTC modification time')
            status,headers,body=get('/login')
            assert status==401 and 'WWW-Authenticate' in headers
            print('GET /login without credentials -> 401')
            for path,marker in (('/login',b'Main-Menu'),('/menu',b'Main-Menu'),('/movie',b'Movie - Search'),('/movie/g',b'Genre'),('/sys',b'Sys-Admin'),('/user',b'User')):
                # login redirect may not carry body; runtime's demo usually directly returns menu
                status,headers,body=get(path,True)
                if status in (301,302,303,307,308):
                    status,headers,body=get(headers['Location'],True)
                assert status==200 and marker in body,(path,status,body[:300])
                print('GET '+path+' with demo credentials -> 200')
            assert proc.poll() is None
            print('Native HTTP integration checks OK')
            assert proc.wait(timeout=20)==0
            print('Timed server stopped normally')
        finally:
            if proc.poll() is None: proc.terminate()
            try: proc.wait(timeout=3)
            except subprocess.TimeoutExpired: proc.kill(); proc.wait()
    output=log.read_text(errors='replace'); print(output,end=''); assert 'TRAP REPORT' not in output
