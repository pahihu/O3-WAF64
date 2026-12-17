# GPCP compiler fixes required by WAF

These patches apply to pahihu/gpcp-JVM at
715a6cca39b6f7738108172a09eb84bfd7c70e42:

* `gpcp-anyptr-box.patch`: the Java emitter must allocate an array box
  for ANYPTR passed by reference. Without it, O3stdWebServer's
  Authenticator.Authorize raises a NullPointerException in AsmHelpers.
* `gpcp-anyptr-frames.patch`: ANYPTR and ANYREC must be represented by
  java.lang.Object references in the ASM verification frames, not TOP.
  Without it, a local ANYPTR used across a conditional branch produces a
  VerifyError when the JVM loads a servlet.

* `gpcp-xhr-frames.patch`: when loading a captured local in its own
  activation record, retain the concrete XHR subtype in verification
  frames. Array allocation can introduce a frame while that receiver
  remains on the stack. Without this fix, O3stdWebUser.Role.Fields fails
  verification. AppReflectionSmoke exercises the original procedure.

* `gpcp-constructor-frames.patch`: keep the initialized record receiver
  in slot zero across stack-map frames for constructor field initialization.
  The original WAF page header allocates several arrays of records in its
  constructor and exercises this on startup.

The WAF build recompiles JavaUtil, AsmHelpers, AsmFrames and AsmUtil and assembles
a private compiler JAR in the build output; the checkout is not modified.
It accepts sources with the fixes already applied. The existing compiler
JAR is used unchanged for the foundation smoke stage. AnyPtrSmoke tests OUT
and VAR writeback and local reference use across a branch.

Apply the patches independently in the gpcp-JVM checkout (skip the first
if it has already been applied):

    git apply /path/to/O3-WAF64/CompilerPatches/gpcp-anyptr-box.patch
    git apply /path/to/O3-WAF64/CompilerPatches/gpcp-anyptr-frames.patch
    git apply /path/to/O3-WAF64/CompilerPatches/gpcp-xhr-frames.patch
    git apply /path/to/O3-WAF64/CompilerPatches/gpcp-constructor-frames.patch

Rebuild the JVM compiler after applying the patches.
