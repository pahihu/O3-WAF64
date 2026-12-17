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
- `--stage shared`: compile all shared O3base, O3host, O3std and O3app
  modules plus AppMovies and the current JVM adapters. Run all smoke
  tests, reflect on records and initialize the original movie/user modules,
  and start/stop a real loopback HTTP server through ServerSmoke.

GPCP's byte-oriented scanner does not decode UTF-8. Compilation inputs are
ASCII, with non-ASCII string contents represented by the compiler's existing
escaped string syntax. UTF-8 originals remain in the utf8 output directory.
The checked JVM adaptations in jvm_compat.py preserve the original ODCs.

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

The HTTP tests use an ephemeral loopback port and a test servlet, not
the movie application or external web service. All execution is headless.
GPCP has no module CLOSE section; O3bbStartup.Shutdown calls
O3bbWebServer.ActionStop, which calls O3stdLog.LogfileStop explicitly.

- ReflectSmoke: inherited exported fields, read-only and hidden fields,
  SET including bit 31, scalar writes, character arrays, nested arrays
  and records, named pointer construction, and ClearFields.
- AppReflectionSmoke: initializes original O3stdWebUser and AppMovies after
  host startup, creates registered Movie and User objects, checks actual
  allocated movie fields and qualified type names.

Remaining: static module reflection for configuration, original
configuration/startup, browser-visible AppMovies, persistence and
authentication verification. Do not expose this test server to untrusted clients.
