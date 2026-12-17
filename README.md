# O³ WAF — BBCP Linux AMD64 and Windows x64

Werner Braun's O3-WAF_GPL_090918 distribution (GPLv3), based on the
supplied Linux AMD64 port. The application and framework are shared.
Both targets use the native 64-bit BlackBox Component Pascal compiler
(DevCompiler64). No BlackBox system files are changed.

## Source layout

    App/               shared demo, HTML, CSS, object data and startup
    O3base/            shared foundation
    O3host/            shared abstract host interfaces
    O3std/             shared standard web framework
    O3app/             shared application helpers
    O3bbCommon/        shared BlackBox implementation and resources
    O3bbLinux/         Linux-specific modules and compile list
    O3bbWindows/       Windows-specific modules and compile list
    Builds/
        linux-amd64/   Code and Sym (all six installed subsystems)
        windows-x64/   Code and Sym (all six installed subsystems)
    SourceChanges/     CP mirrors of changed modules; historical Linux diff
    Tests/             witnesses, integration tests and actual test logs

The platform directories are **overlays**, not new BlackBox subsystem
names. When installed, O3bbCommon plus exactly one platform overlay form
the normal O3bb directory. All MODULE names and imports stay O3bb...;
nothing needs renaming inside Component Pascal sources. Common modules
are not duplicated. Each platform has 75 modules; its compiled Code/Sym
files must not be mixed with the other target. ODC source files are the
authoritative compiler inputs; CP mirrors are for review.

## Installation

Use separate BBCP x64 installations, one per OS, built from the bbcp
64bit branch (https://github.com/pahihu/bbcp). The Linux binary set
was tested with release 201202 (2.0-a1) and a newer self-hosted build.
The Windows binary set was cross-compiled against Windows x64 BBCP
symbols from commit 4a240b61390a022961e151b7d4535949c2a74594.
For another compiler/runtime revision, prefer a clean native rebuild
using --source-only. Windows x64 is a cross-compiled candidate, not a
runtime-tested release.

From this archive's extracted directory, using Python 3:

Linux:
    
    python3 install.py /path/to/blackbox --platform linux-amd64

Windows (PowerShell):

    python .\install.py C:\BlackBox64 --platform windows-x64

The platform is automatically selected from the host OS if omitted.
The installer refuses existing WAF directories so it cannot silently
overwrite application data. Back up App/Objects and move the old six
WAF subsystems aside before installing, then restore your own objects
if appropriate. It does not install or modify the BBCP system.

To rebuild from source instead of using the prebuilt Code/Sym files:

    python3 install.py /path/to/blackbox --platform linux-amd64 --source-only
    python .\install.py C:\BlackBox64 --platform windows-x64 --source-only

Alternatively, manually copy App, O3base, O3host, O3std and O3app.
Copy O3bbCommon as O3bb, merge the contents of O3bbLinux OR O3bbWindows
into it, and optionally merge the corresponding Builds platform folder
into the installation root. Do not copy the O3bbLinux/O3bbWindows
directories under their literal names into an active BlackBox installation.
For a source-only install create empty Code and Sym folders in the six
subsystems if necessary. Never keep Linux and Windows code together.

## Native compilation

From the target BlackBox root, Linux:

    printf 'DevCompiler64.InitLogMarks\nDevCompiler64.CompileSubs O3base O3host O3std O3app O3bb App\n' | ./run-BlackBoxInterp

Windows PowerShell:

    @(
        'DevCompiler64.InitLogMarks'
        'DevCompiler64.CompileSubs O3base O3host O3std O3app O3bb App'
    ) | .\BlackBoxInterp.exe

Check the compiler log for diagnostics, even if the interpreter exits
with status zero. To rebuild after a platform switch start with an
empty Code/Sym set for **every** WAF subsystem, including the shared
ones. The target-specific O3bb/CompileList.odc is also available for
GUI compilation, followed by App/CompileList.odc.

## Run the application

Headless Linux:

    printf 'AppStartup.Serve\n' | ./run-BlackBoxInterp

Headless Windows PowerShell:

    'AppStartup.Serve' | .\BlackBoxInterp.exe

For a 30-second test replace the command with AppStartup.ServeFor(30).
In graphical BlackBox either invoke the original O³ -> Start WebApp
menu or insert a Commander for AppStartup.Start. The GUI launches the
default browser via Dialog.OpenExternal. Stop using
O3bbWebServer.ActionStop.

Open http://127.0.0.1:8000/ (the demo tries ports 8000 through 8010).
The demo account is Admin / Admin. The original framework uses legacy
authentication/password handling and is not security audited. Keep the
default loopback listener; do not expose this demo over the network
or use it for production without a security review.

## Windows port

| Module | Linux | Windows x64 |
|---|---|---|
| O3bbHostNet | nonblocking POSIX TCP | Winsock 2, native 64-bit SOCKET, nonblocking accept/connect, zero-timeout select and SO_ERROR, partial I/O, exclusive bind, idempotent close |
| O3bbHostUtil | clock_gettime, localtime/gmtime | WinApi.GetLocalTime/GetSystemTime including milliseconds |
| O3bbHostFiles | LinFiles native UTC stat time | WinFiles.FileList UTC time from FileTimeToSystemTime; second resolution |
| O3bbPlatform | POSIX usleep | WinApi.Sleep |
| O3bbOdbc | unixODBC, ccall | ODBC32.dll, ms64 |

O3bbWinsock supplies a limited native Win64 ABI with runtime guards for
pointer sizes, sockaddr, addrinfo, fd_set and timeval offsets. WSAStartup
is lazy, held for the life of the process to avoid cleanup while live
streams may still be finalized. DNS lookup is synchronous, as on Linux.
The Windows ODBC foreign declarations use LLP64: pointer-sized handles,
64-bit SQLLEN/SQLULEN, 32-bit SQLINTEGER, UTF-16 SQLWCHAR. The common
O3bbHostSqlDbOdbc retains the Linux port's stable BLOB/indicator buffers.
Initialize it explicitly using O3bbHostSqlDbOdbc.Install before
O3hostSqlDb.Get("ODBC"). Use 64-bit Windows ODBC drivers and 64-bit DSNs;
on Linux use unixODBC. The file-based Movies example does not need ODBC.

The shared AppStartup no longer imports the Linux POSIX interface:
the platform-specific Sleep is behind O3bbPlatform. The four obsolete
original modules O3bbWin, O3bbRegistry, O3bbAppToService and O3bbDebug
remain excluded, just as in the supplied Linux port. The original
Windows service installer/registry customizations and old x86 trap
viewer are not restored. Use normal process/service supervision and
BBCP diagnostics; no separate Windows service integration is supplied.
GUI interaction and database-specific SQL dialects are not verified.

## Test procedure

Tests/test-install.py checks binary and source-only installation for
both platforms, exclusive overlays, module/code/symbol completeness,
and protection of existing demo data.

    python Tests/test-install.py

On a disposable native installation (port 8000 must be free):

    python Tests/http-check.py /path/to/blackbox
    python Tests/http-check.py C:\BlackBox64

On Linux it uses a disposable WAF overlay; on Windows it copies the
BBCP installation to a temporary directory because WinFiles uses the
executable directory. It exercises start page, byte-exact CSS/icon,
UTC Last-Modified, authentication, Movies/Genre, System/User and
timed shutdown. It launches the actual native interpreter.

To test clock, nonblocking sockets, occupied port, client/server data
and repeated close, copy Tests/HostCheck.odc to O3bb/Mod, then use
the same compiler commands above followed by O3bbHostCheck.Run.
Port 18285 must be free. Or pass --tests during a fresh install to
also copy the test sources. Compile Tests/DbTest.odc too for the
optional ODBC witness: register a 64-bit driver named SQLite3
(or adapt its connection string), run O3bbDbTest.Run, and verify
Unicode and two BLOB parameters. This creates waf-test.sqlite; use
a disposable tree. The SQLite test is not a test of SQL Server/MySQL.

Native Windows example (PowerShell) after copying the two ODCs:

    @(
        'DevCompiler64.InitLogMarks'
        'DevCompiler64.CompileSubs O3bb'
        'O3bbHostCheck.Run'
    ) | .\BlackBoxInterp.exe

Run O3bbDbTest.Run separately only if SQLite3 ODBC is installed.
Expected host output: Host clock, nonblocking socket and close checks OK.
Expected ODBC output: ODBC SQLite round trip OK.

## Verification status

- Linux: all 75 modules compiled; native socket/clock witness passed.
  Packaged binaries tested with both the newer self-hosted BBCP and
  original Linux amd64 release 201202; HTTP integration passed.
- Windows x64: all 75 modules cross-compiled using the self-hosted
  Linux amd64 compiler with Windows target symbol files. Both host
  and ODBC witness sources also cross-compiled. The same record
  layout declarations passed size/offset assertions under the native
  AMD64 compiler on Linux (not an execution of Winsock).
- Windows runtime: attempted using Wine 10.0, but Wine aborted with
  double free or corruption before the BBCP baseline interpreter
  started. Therefore the Windows HTTP, socket, ODBC and GUI runtime
  tests have not been performed. Run the above witnesses on Windows.
- New ODBC runtime tests were not run on Linux because the SQLite
  ODBC driver was unavailable; prior Linux ODBC results from the
  supplied archive are preserved under Tests/Linux-baseline.
- Actual build, HTTP, host, install, ABI-layout and Wine probe logs
  are stored in Tests/. Historical Linux results are distinguished
  from the new ones. The archive retains the original license/terms.
