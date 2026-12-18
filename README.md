# O³ WAF — BBCP Linux AMD64, Windows x64 and macOS ARM64

Werner Braun's O3-WAF_GPL_090918 distribution (GPLv3), based on the
supplied Linux AMD64 port. The application and framework are shared.
All targets use native 64-bit BlackBox Component Pascal: DevCompiler64
on x64, DevCompiler on Apple Silicon. No BlackBox system files are changed.

## Source layout

    App/               shared demo, HTML, CSS, object data and startup
    O3base/            shared foundation
    O3host/            shared abstract host interfaces
    O3std/             shared standard web framework
    O3app/             shared application helpers
    O3bbCommon/        shared BlackBox implementation and resources
    O3bbLinux/         Linux-specific modules and compile list
    O3bbWindows/       Windows-specific modules and compile list
    O3bbMacOS/         macOS ARM64-specific modules and compile list
    Builds/
        linux-amd64/   Code and Sym (all six installed subsystems)
        windows-x64/   Code and Sym (all six installed subsystems)
        macos-arm64/   Code and Sym (all six installed subsystems)
    SourceChanges/     CP mirrors of changed modules; historical Linux diff
    Tests/             witnesses, integration tests and actual test logs

The platform directories are **overlays**, not new BlackBox subsystem
names. When installed, O3bbCommon plus exactly one platform overlay form
the normal O3bb directory. All MODULE names and imports stay O3bb...;
nothing needs renaming inside Component Pascal sources. Common modules
are not duplicated. Each platform has 75 modules (macOS: 73 Code and 75 Sym files, because
the two native library interfaces are symbol-only); its compiled Code/Sym
files must not be mixed with the other target. ODC source files are the
authoritative compiler inputs; CP mirrors are for review.

## Headless JVM target

The fourth overlay, `O3bbJVM`, uses GPCP's JVM backend and the original
framework modules without a native BlackBox installation. `BlackBoxJVM`
is reserved for reusable headless compatibility services.

Build and run the original movie application using the commands in
[Tests/JVM/README.md](Tests/JVM/README.md). The shared build tests the
original configuration and startup, authentication, and movie CRUD over
loopback HTTP. It restarts the JVM to check the on-disk object store.
The [headless BlackBox command interpreter](Tests/JVM/README.md#blackbox-command-interpreter)
supports parameterized commands and command lists through Dialog.Call,
configuration files and a console launcher.
The [optional JDBC configuration](Tests/JVM/README.md#use-a-sql-database)
uses the original SQL object store with MySQL, MariaDB,
[PostgreSQL](Tests/JVM/README.md#use-postgresql-with-pgjdbc), or an
[embedded H2 database](Tests/JVM/README.md#use-an-embedded-h2-database).

## Installation

Use separate BBCP native installations, one per OS, built from the bbcp
64bit branch (https://github.com/pahihu/bbcp). The Linux binary set
was tested with release 201202 (2.0-a1) and a newer self-hosted build.
The Windows binary set was cross-compiled against Windows x64 BBCP
symbols from commit 4a240b61390a022961e151b7d4535949c2a74594.
For another compiler/runtime revision, prefer a clean native rebuild
using --source-only. The user confirmed that the Windows web app works natively.
The macOS build was generated and exercised with the native ARM64 compiler
under QEMU; physical Apple Silicon verification remains pending.

From this archive's extracted directory, using Python 3:

Linux:
    
    python3 install.py /path/to/blackbox --platform linux-amd64

Windows (PowerShell):

    python .\install.py C:\BlackBox64 --platform windows-x64

macOS (Apple Silicon, launch BBCP.app once first):

    python3 install.py /path/to/BBCP.app --platform macos-arm64

The installer resolves the app's image-id to its writable workspace under
~/Library/Application Support/BBCP/. You can also specify that workspace
directly. The signed application bundle is not modified. The platform is
automatically selected on Linux AMD64, Windows x64 and macOS ARM64 if omitted.
The installer refuses existing WAF directories so it cannot silently
overwrite application data. Back up App/Objects and move the old six
WAF subsystems aside before installing, then restore your own objects
if appropriate. It does not install or modify the BBCP system.

To rebuild from source instead of using the prebuilt Code/Sym files:

    python3 install.py /path/to/blackbox --platform linux-amd64 --source-only
    python .\install.py C:\BlackBox64 --platform windows-x64 --source-only

Alternatively, manually copy App, O3base, O3host, O3std and O3app.
Copy O3bbCommon as O3bb, merge the contents of O3bbLinux OR O3bbWindows OR O3bbMacOS
into it, and optionally merge the corresponding Builds platform folder
into the installation root. Do not copy the O3bbLinux/O3bbWindows/O3bbMacOS
directories under their literal names into an active BlackBox installation.
For a source-only install create empty Code and Sym folders in the six
subsystems if necessary. Never mix platform-specific Code/Sym files.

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
all three platforms, exclusive overlays, module/code/symbol completeness,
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
  started. The user subsequently confirmed the web app works on physical Windows.
  Automated Windows ODBC and GUI coverage remains pending.
- New ODBC runtime tests were not run on Linux because the SQLite
  ODBC driver was unavailable; prior Linux ODBC results from the
  supplied archive are preserved under Tests/Linux-baseline.
- Actual build, HTTP, host, install, ABI-layout and Wine probe logs
  are stored in Tests/. Historical Linux results are distinguished
  from the new ones. The archive retains the original license/terms.

## macOS (Apple Silicon) port

Uses the existing native BBCP ARM64 runtime (64bit branch). Native macOS
socket, clock, file timestamp, sleep and ODBC interfaces are in O3bbMacOS;
the same application data, web framework and database adapter are shared
with the x64 ports. The native compiler required two improvements:
read-only covariant IN ARRAY OF ANYPTR arguments, and larger local
frames. Both improvements are integrated in the current BBCP 64bit
branch. For an older BBCP revision without those fixes, apply the
accompanying bbcp-arm64-waf-compiler-limits.patch to the BBCP repository
(not this WAF directory) and rebuild the native ARM64 compiler/application
before doing a source rebuild. Do not reapply the patch to an updated BBCP.
The demo's original shared Pivots and ODBC modules are unchanged; no reduced
buffer workaround is needed.

After installation, run the web app from the writable workspace printed
by install.py, not from the application bundle:

    APP="/path/to/BBCP.app"
    WORKSPACE="$HOME/Library/Application Support/BBCP/$(cat "$APP/Contents/Resources/BlackBox/image-id")"
    cd "$WORKSPACE"
    "$APP/Contents/MacOS/bbcp-command.macho" AppStartup Serve

Open http://127.0.0.1:8000/ in a browser. Stop the headless process with
Ctrl+C. For GUI startup use AppStartup.Start / O3bbWebServer.ActionStop
as on the other platforms; the GUI has not been tested on physical Mac.

To rebuild from source instead, add --source-only to install.py, then
from the extracted WAF archive (with APP and WORKSPACE as above):

    python3 build-macos.py "$WORKSPACE" "$APP/Contents/MacOS/bbcp-command.macho"

This exports the installed ODC source text in dependency order, compiles
it natively using the BBCP command launcher's `compile` subcommand,
and cleans up the temporary CP files. Existing CP files are not
overwritten. The older test-harness-only `compile-compat` spelling is
not accepted by the current native launcher. The same `compile`
subcommand is used for the HTTP test witness.

Run `python3 Tests/test-macos-build.py` to check the build command,
source ordering and temporary-file handling without an Apple Silicon runtime.
For GUI rebuilding, compile the modules in O3bb/CompileList.odc order using
DevCompiler, then App/CompileList.odc.
The macOS version of O3bbDev uses DevCompiler rather than DevCompiler64.
Native DevProfiler is not available on ARM64; its WAF profiling setting
reports elapsed request time rather than a per-procedure profile.

ODBC is optional and is not needed for the demo. Install native ARM64
unixODBC (e.g. brew install unixodbc) and a native driver; use UTF-16
SQLWCHAR, not macOS iODBC's different wide-character ABI. The interface
loads libodbc.2.dylib; the native resolver also searches /opt/homebrew/lib.
For the SQLite witness, configure a driver named SQLite3 in unixODBC.

Mac automated tests, from the extracted archive and a disposable BBCP
workspace:

    python3 Tests/http-check.py "$WORKSPACE" "$APP/Contents/MacOS/bbcp-command.macho"

To compile the socket/clock and optional ODBC witness, install with
--tests (or copy Tests/Mac/*.odc into O3bb/Mod), then run:

    python3 build-macos.py "$WORKSPACE" "$APP/Contents/MacOS/bbcp-command.macho" --tests
    cd "$WORKSPACE"
    "$APP/Contents/MacOS/bbcp-command.macho" O3bbHostCheck Run
    "$APP/Contents/MacOS/bbcp-command.macho" O3bbDbTest Run

The ODBC test uses a disposable waf-test.sqlite file. Expected results:
Host clock, nonblocking socket and close checks OK; ODBC SQLite round
trip OK.

### macOS verification

* All 75 modules compiled with the rebuilt, directly linked ARM64 native
  compiler (73 OCF and 75 OSF). A Mach-O audit independently verified
  dyld rebases, bindings and signature hashes.
* On ARM64 Linux/QEMU, the actual native Mach-O compiler and loaded WAF
  modules ran via the BBCP command-Mach-O test harness. A test-only ABI
  adapter translates Darwin socket constants/layouts and file metadata
  to Linux equivalents and resolves unixODBC to ARM64 Linux unixODBC.
  It is not part of the production port and is not required on macOS.
* Passed: nonblocking socket/clock witness, real HTTP start page,
  exact static bytes and UTC timestamps, authentication, Movies/Genre,
  System/User, timed stop, and SQLite ODBC Unicode/BLOB round trip.
* The native compiler regression verifies zero-initialized >256 KiB
  local arrays, nested access and garbage collection with live local
  typed pointers, plus readonly ANYPTR array covariance. Negative tests
  reject writable covariance and >1,000,000 bytes of local storage.
* Physical macOS dyld/OS/GUI interaction, sniffer GUI and native macOS
  ODBC drivers still need testing. QEMU results are not a substitute
  for verification on an Apple Silicon Mac.
