# GPCP compiler fixes required by WAF

`gpcp-anyptr-box.patch` applies to pahihu/gpcp-JVM at
715a6cca39b6f7738108172a09eb84bfd7c70e42. The Java emitter must allocate
an array box for ANYPTR when it is passed by reference, just as for
other reference/value types. Without it, compiling O3stdWebServer's
Authenticator.Authorize raises a NullPointerException in AsmHelpers.

The WAF build recompiles only JavaUtil with that one change and assembles
a private compiler jar in the build output; the checkout is not modified.
The existing compiler jar is used unchanged for the foundation smoke stage.
AnyPtrSmoke tests OUT and VAR parameter writeback with actual record data.

The source patch can also be applied independently in the gpcp-JVM checkout:

    git apply /path/to/O3-WAF64/CompilerPatches/gpcp-anyptr-box.patch

Rebuild the JVM compiler after applying the patch.
