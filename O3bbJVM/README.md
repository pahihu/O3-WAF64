# Headless JVM host overlay

The logical module prefix stays O3bb; this target does not merge into a native
BlackBox installation. Host implementations live in Mod as UTF-8 CP source.
HostUtil implements the existing clock and log interfaces using Java Calendar,
System.nanoTime and PrintStream. LogNew uses stdout; ErrNew uses stderr.
HostUtilSmoke installs and exercises both adapters without native BlackBox.

Remaining: O3bbConfig, HostFiles, HostNet, HostReflect, Meta, Startup and
WebServer (and optional database/dispatcher adapters); keep the abstract
O3host contracts. The original framework and AppMovies compile in the shared
stage, but the HTTP server does not yet start.
