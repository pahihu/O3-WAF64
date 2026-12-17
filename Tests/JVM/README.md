# JVM port: first milestone

Use Python 3.9+ and the pahihu/gpcp-JVM checkout. From O3-WAF64:

    python3 Tests/JVM/test_build_jvm.py
    python3 build-jvm.py --gpcp ../gpcp-JVM --output Builds/jvm

The output directory must be new (choose another path for a repeated run).
Use --stage extract to produce UTF-8 source mirrors and dependencies.json
without Java. The default smoke stage compiles the original O3baseConst and
O3baseCrypt and runs FoundationSmoke. Use --stage base in a new output
directory to attempt the whole O3base layer and expose remaining compiler
incompatibilities. This is diagnostic until every module compiles.

GPCP's byte-oriented scanner does not decode UTF-8. Compilation inputs are
ASCII, with non-ASCII string contents represented by the compiler's existing
escaped string syntax. UTF-8 originals remain in the utf8 output directory.

Remaining: compiler compatibility of the base layer, host contracts and
BlackBoxJVM modules, JVM files/sockets/reflection, original server startup,
then HTTP/session/forms/static files/persistence and shutdown tests. No
HTTP functionality is represented by the foundation test.
