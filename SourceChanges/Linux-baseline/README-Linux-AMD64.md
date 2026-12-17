# O³ WAF — BlackBox Linux AMD64 port

Port of Werner Braun's O3-WAF_GPL_090918 distribution (GPLv3).
Target: BBCP Linux AMD64 2.0-a1, release tag 201202:
https://github.com/pahihu/bbcp/releases/tag/201202

The archive contains the 6 original subsystems (O3base, O3host, O3std,
O3app, O3bb, App), 74 native AMD64 OCF/OSF pairs, source ODCs, the Movies
demonstrator and the original HTML/CSS and object data. The original archive
contained 76 modules: 4 Windows-only or ABI-incompatible modules are excluded
and 2 Linux foreign-interface modules are added. No BlackBox system files
are modified. The supplied OCF/OSF files are **not** i386 or ARM64 binaries.

## Installation & execution

1. Use a fresh Linux AMD64 BBCP installation or back up an existing WAF
   installation, including App/Objects. Remove any previous WAF Code/Sym
   directories (do not mix 32-bit and 64-bit object files).
2. Copy O3base, O3host, O3std, O3app, O3bb and App into the BlackBox root.
   Preserve directory and filename case. Do not copy any old WAF System/Config
   over the native Linux configuration.
3. For headless operation, from the BlackBox root:

       printf 'AppStartup.Serve\n' | ./run-BlackBoxInterp

   Open http://127.0.0.1:8000/ in a browser. The demo tries 8000 through 8010.
   For a timed run (seconds), use:

       printf 'AppStartup.ServeFor(30)\n' | ./run-BlackBoxInterp

   In graphical BlackBox start the original O³ -> Start WebApp command,
   or execute AppStartup.Start via a Commander. This uses Dialog.OpenExternal
   (the Linux GUI's xdg-open integration); stop it with
   O3bbWebServer.ActionStop. For another installation the symbols and code
   may need rebuilding. The GUI path needs a working GTK/X session and was
   not exercised here.

The original demo login is Admin / Admin, and the original password scheme
is legacy. The default listener is now 127.0.0.1. Do not expose this unmodified
2009 demo to a network or use it for production; it has not received a
security audit, and HTTP Basic authentication is not protected by TLS.
App/Objects is writable application data. Back it up before running.

## Recompile with the native compiler

From the BlackBox installation root:

    printf 'DevCompiler64.InitLogMarks\nDevCompiler64.CompileSubs O3base O3host O3std O3app O3bb App\n' | ./run-BlackBoxInterp

The compiler uses dependency ordering; make sure the output contains no
compiler errors. O3bb/CompileList.odc is also updated for GUI use. The original
Windows startup config, Windows custom menus and executable packlist are
intentionally excluded; use the standard Linux BlackBox startup and launcher.

## What changed

- O3bbHostNet: Linux IPv4 sockets, native getaddrinfo, nonblocking accept4 and
  connect, zero-timeout poll, SO_ERROR, MSG_NOSIGNAL, partial reads/writes,
  idempotent close and finalization. DNS resolution itself is synchronous.
- O3bbHostUtil: Linux realtime clock, UTC/local conversion, milliseconds,
  and existing Kernel.Time tick source.
- O3bbHostFiles: portable BlackBox Files API, native UTC mtime for filesystem
  files in the locator's actual directory. Unknown/packed/overlay-only
  timestamps remain unset rather than guessing. O3stdWebUtil fixes an
  original uninitialized path/name bug for file modification headers.
- O3bbPosix: two small Linux libc declarations not in the stock release.
- O3bbHostSqlDbOdbc and O3bbOdbc: unixODBC libodbc.so.2, SysV foreign calls,
  64-bit handles, SQLLEN/SQLULEN, SQLWCHAR UTF-16, stable BLOB bind buffers
  and indicators. The driver is installed explicitly, so file-persistence
  applications have no hard ODBC dependency. Run O3bbHostSqlDbOdbc.Install
  once before using O3hostSqlDb.Get("ODBC"); the command is idempotent.
  On Debian/Ubuntu install libodbc2 and an appropriate driver, e.g.
  libsqliteodbc. SQLite is used for testing generic ODBC operations only;
  existing WAF MySQL/MS SQL-specific SQL generation has not been tested.
- O3bbDev: calls the native DevCompiler64, not the 32-bit compiler.
- O3bbWebServer and O3bbWebDispatcher: use native BlackBox diagnostics rather
  than loading the obsolete O3bbDebug heap/stack walker.
- AppStartup: loopback default, optional browser, and console Serve/ServeFor.

Excluded O3bbWin, O3bbRegistry, O3bbAppToService, O3bbDebug: respectively
Windows process APIs, registry, Windows service installer and old x86
trap viewer with unsafe pointer/layout assumptions. Linux browser launch is
handled through Dialog.OpenExternal; use the normal Linux process supervisor
for services. The custom WAF trap-log feature was not ported. GUI printing,
dialogs and profiler commands compile but were not interactively tested.

SourceChanges contains plain-text CP copies of changed/new modules and
a unified source diff for review; the editable ODCs are the build inputs.
The ODBC constant/signature subset follows the BlackBox WinSql interface and
standard unixODBC headers, with the Linux calling convention/LP64 adaptation.

## Verification

Native x86-64 BBCP release 201202 used as the compiler and runtime; no
emulation. Tests/build.log records all 74 successful compilations from a
fresh tree. Tests/http.log records actual HTTP requests, byte-exact CSS/icon
delivery, UTC Last-Modified, authentication challenge, login, Movies/Genre,
System and User pages, and timed server shutdown. Tests/host-odbc.log records
native clock, TCP sockets (including occupied port, client/server data and
close) and actual unixODBC SQLite execution with Unicode text and two BLOB
parameters. The DB driver used was Debian libsqliteodbc 0.99991-2.

Repeat the HTTP test from a clean demo installation (port 8000 must be free):

    python3 /path/to/Tests/http-check.py /path/to/blackbox

Repeat the native host and optional ODBC witness on a disposable installation:

    cp /path/to/Tests/HostCheck.odc O3bb/Mod/
    # Optional: install/configure SQLite3 unixODBC driver, then obtain DbTest.odc:
    cp /path/to/Tests/DbTest.odc O3bb/Mod/
    printf 'DevCompiler64.InitLogMarks\nDevCompiler64.CompileSubs O3bb\nO3bbHostCheck.Run\nO3bbDbTest.Run\n' | ./run-BlackBoxInterp

HostCheck uses loopback port 18285 (must be free). DbTest expects a driver
registered as SQLite3 and creates waf-test.sqlite in the work directory.
For tests without ODBC omit DbTest.odc and O3bbDbTest.Run. Do not run these
tests against production data.

The original GPL license and terms are preserved in the archive.
