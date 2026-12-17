# Headless JVM port

Use Python 3.9+ and the pahihu/gpcp-JVM checkout. From O3-WAF64:

    python3 Tests/JVM/test_build_jvm.py
    python3 build-jvm.py --gpcp ../gpcp-JVM --stage shared --output Builds/jvm

The output directory must be new (choose another path for a repeated run).

- `--stage extract`: UTF-8 source mirrors and dependencies.json without Java.
- `--stage smoke` (default): original O3baseConst, O3baseCrypt and
  FoundationSmoke with the unmodified compiler.
- `--stage base`: compile O3base and the concrete JVM utility, socket and
  filesystem adapters, and run their smoke tests.
- `--stage shared`: compile the shared framework, JVM adapters and original
  AppStartup and AppMovies. Run the smoke tests and the original movie
  application over loopback HTTP with a disposable copy of its object files.

GPCP's byte-oriented scanner does not decode UTF-8. Compilation inputs are
ASCII, with non-ASCII string contents represented by the compiler's existing
escaped string syntax. UTF-8 originals remain in the utf8 output directory.
The checked JVM adaptations in jvm_compat.py preserve the original ODCs.

## Run the movie demo

From the repository root, after the shared build above, create a working
directory for the demo. Startup reads and compacts the files in
`App/Objects` within this directory.

    export JROOT="$(cd ../gpcp-JVM && pwd)"
    mkdir Builds/jvm-demo && cp -R App Builds/jvm-demo/
    cd Builds/jvm-demo
    java -Djava.awt.headless=true -cp "../jvm/classes:$JROOT/libs" CP.O3bbMovieDemo.O3bbMovieDemo

On Windows, use `;` between the classpath entries. Open
[http://127.0.0.1:8000/](http://127.0.0.1:8000/) and use `Admin` / `Admin`
for the supplied demo data. The launcher prints the actual port. Press
Ctrl+C to stop, or pass a positive number of seconds after the class name
for an automatically timed run.

The loader reads `ConfigPre.txt`, `Config.txt`, then `ConfigPost.txt`
from the working directory. When there is no top-level `ConfigPost.txt`,
it uses the supplied `App/ConfigPost.txt` to call `AppStartup.Start`.
Use the original `key value` syntax for exported variables and
`Module.Command` or `Module.Command()` for exported parameterless commands.
The JVM loader supports variable and array paths, and uses the original
configuration parser for comments and quoted values. BlackBox interpreter
expressions and command arguments are outside this compatibility layer.
To choose a single port, for example, put the following in `Config.txt`.

    AppStartup.httpPort 8080
    AppStartup.httpPortMax 8080

## Regression tests

- FoundationSmoke: Base64 and Unicode.
- WebBaseSmoke: signed hexadecimal limits, string sets, HTML attributes,
  CSV CRLF and URL query decoding.
- AnyPtrSmoke: OUT/VAR ANYPTR and verifier frames for local ANYPTR.
- HostUtilSmoke: local and UTC timestamps, monotonic ticks, stdout/stderr.
- HostNetSmoke: nonblocking loopback, binary byte ranges, bind conflict,
  invalid port, EOF and explicit close.
- HostFilesSmoke: random access, independent riders, lock conflict,
  read-only reopen, file and directory listings, dates, rename/delete,
  temporary file creation and explicit close.
- ServerSmoke / jvm_http_test.py: real HTTP GET, POST form decoding,
  session reuse, binary static-file delivery, HEAD, sequential keep-alive,
  split request headers, 404, missing Host 400, request logs and shutdown.

- ReflectSmoke: inherited exported fields, read-only and hidden fields,
  SET including bit 31, scalar writes, character arrays, nested arrays
  and records, named pointer construction, ClearFields, module variable
  paths, date/time conversion, and exported command lookup and invocation.
- AppReflectionSmoke: initializes original O3stdWebUser and AppMovies after
  host startup, creates registered Movie and User objects, checks actual
  allocated movie fields and qualified type names.

- jvm_movie_test.py: real HTTP through the original AppStartup, bundled
  assets and objects, missing and incorrect credentials, login with the
  demo credentials, and movie creation, search, update and confirmed deletion.
  Fresh JVM processes verify that creation, updates and deletions persist.

Each HTTP test picks an available loopback port. GPCP has no module CLOSE
section. The launcher explicitly closes the listener, log and object store.
The legacy demo is intended for local use with the supplied credentials.
