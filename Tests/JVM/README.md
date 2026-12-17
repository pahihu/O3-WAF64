# Headless JVM port

Use Python 3.9+ and the pahihu/gpcp-JVM checkout. From O3-WAF64:

    python3 Tests/JVM/test_build_jvm.py
    python3 build-jvm.py --gpcp ../gpcp-JVM --stage base --output Builds/jvm

The output directory must be new (choose another path for a repeated run).

- `--stage extract`: UTF-8 source mirrors and dependencies.json without Java.
- `--stage smoke` (default): original O3baseConst and O3baseCrypt and
  FoundationSmoke with the unmodified compiler.
- `--stage base`: compile the complete 33-module O3base layer, run the
  foundation and web-base tests and the compiler ANYPTR boxing regression.
- `--stage shared`: diagnostic compile of the shared host contracts,
  standard modules, and application modules. Not yet a supported server build.

GPCP's byte-oriented scanner does not decode UTF-8. Compilation inputs are
ASCII, with non-ASCII string contents represented by the compiler's existing
escaped string syntax. UTF-8 originals remain in the utf8 output directory.
The checked JVM adaptations in jvm_compat.py preserve the original ODCs.

WebBaseSmoke checks signed hexadecimal limits, string sets, HTML attributes,
CSV CRLF output and URL-encoded query parsing with repeated values.
AnyPtrSmoke checks OUT and VAR ANYPTR parameter writeback. See CompilerPatches
for the isolated compiler fix, built into a private jar automatically.

Remaining: finish shared framework compilation; reusable BlackBoxJVM runtime,
JVM files/sockets/reflection, original server startup, then HTTP/session/forms/
static files/persistence and shutdown tests. No HTTP listener is implemented.
