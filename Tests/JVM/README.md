# Headless JVM port

Use Python 3.9+ and the pahihu/gpcp-JVM checkout. From O3-WAF64:

    python3 Tests/JVM/test_build_jvm.py
    python3 build-jvm.py --gpcp ../gpcp-JVM --stage shared --output Builds/jvm

The output directory must be new (choose another path for a repeated run).

- `--stage extract`: UTF-8 source mirrors and dependencies.json without Java.
- `--stage smoke` (default): original O3baseConst and O3baseCrypt and
  FoundationSmoke with the unmodified compiler.
- `--stage base`: compile the complete 33-module O3base layer, run the
  foundation and web-base tests, the compiler ANYPTR boxing regression, and
  the first concrete JVM host adapter (clock and console logging).
- `--stage shared`: compile all shared O3base, O3host, O3std and O3app modules,
  plus the original AppMovies servlet module; run the same runtime smoke
  tests. AppStartup and the platform server implementation remain unported.

GPCP's byte-oriented scanner does not decode UTF-8. Compilation inputs are
ASCII, with non-ASCII string contents represented by the compiler's existing
escaped string syntax. UTF-8 originals remain in the utf8 output directory.
The checked JVM adaptations in jvm_compat.py preserve the original ODCs.

WebBaseSmoke checks signed hexadecimal limits, string sets, HTML attributes,
CSV CRLF output and URL-encoded query parsing with repeated values.
HostUtilSmoke checks UTC and non-UTC local timestamps, monotonic ticks,
and separate stdout/stderr routing.
AnyPtrSmoke checks OUT and VAR ANYPTR parameter writeback. See CompilerPatches
for the isolated compiler fix, built into a private jar automatically.

GPCP has no module CLOSE section; the future launcher must explicitly call
O3stdLog.LogfileStop at shutdown.

Remaining: reusable BlackBoxJVM runtime,
JVM files/sockets/reflection, original server startup, then HTTP/session/forms/
static files/persistence and shutdown tests. No HTTP listener is implemented.
