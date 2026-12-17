# Headless JVM host overlay

The logical module prefix stays O3bb; this target does not merge into a native
BlackBox installation. Host implementations will live in Mod as UTF-8 CP source.
The current milestone stages the existing WAF and checks its original foundation
on GPCP. It does not yet start the HTTP server. The remaining host modules are
O3bbConfig, HostFiles, HostNet, HostReflect, HostUtil, Meta, Startup and WebServer
(and optional database/dispatcher adapters); keep the abstract O3host contracts.
No GUI, native foreign libraries or ODC runtime loader are required for the
initial foundation milestone.
