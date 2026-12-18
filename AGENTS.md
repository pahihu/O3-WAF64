# O3-WAF development instructions

- Preserve native Linux, Windows and macOS overlays, original module names,
  ODC source authority and licenses.
- The fourth target is headless GPCP-JVM; use O3bbJVM for host implementation
  and BlackBoxJVM for reusable non-GUI BlackBox compatibility modules.
- Generate source mirrors from ODC with odc_source.py; never manually edit
  generated source or mix native Code/Sym with JVM class/cps files.
- Keep O3base, O3host, O3std, O3app and App shared as far as compiler semantics
  permit. Do not rewrite the web framework in Java.
- Keep source conversion and dependency ordering deterministic. Compile into a
  fresh build directory. Accumulate automated tests, checking compiler output
  and runtime assertions; test Java 8, 11 and 17.
- Do not claim HTTP startup or platform support until end-to-end tests pass.
- The JVM launcher must invoke O3stdLog.LogfileStop explicitly at shutdown;
  GPCP has no module CLOSE section. The JVM compiler patch is isolated in
  CompilerPatches; do not mutate the supplied compiler checkout.
- Exercise real loopback HTTP using Tests/JVM/ServerSmoke.cp and
  jvm_http_test.py. Keep the fixture separate from the original application.
- Use SecureRandom for generated JVM session IDs. Bind to loopback by
  default; this legacy protocol is not yet security-audited.
- Do not depend on JVM finalization to retire static response file handles.
  Explicitly close writable files and listeners; keep anonymous blobs in
  the original memory-file factory until runtime lifetime support exists.
- Generate reflection metadata from GPCP exported symbols via jvm_meta.py;
  preserve CP field visibility and types rather than infer them from Java
  primitive or array types. Keep bbmeta.properties on the runtime classpath.
  Run ReflectSmoke and AppReflectionSmoke with the existing HTTP tests.
- Keep StdInterpreter's command grammar and checked argument conversion
  compatible with the original BlackBox interpreter. Only exported CP
  procedure signatures from jvm_meta.py authorize invocation; never
  expose arbitrary Java reflection or HTTP-supplied command strings.
  Run InterpreterSmoke alongside the shared test suite.
