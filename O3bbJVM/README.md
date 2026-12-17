# Headless JVM host overlay

The logical module prefix stays O3bb; this target does not merge into a native
BlackBox installation. Host implementations live in Mod as UTF-8 CP source.

* HostUtil: local and UTC time, monotonic ticks, stdout/stderr and
  SecureRandom for generated session IDs.
* HostNet: nonblocking TCP using SocketChannel and ServerSocketChannel.
  Pending connects are polled; a read returns zero on no data, and EOF
  closes the stream. DNS resolution itself may block. Close is explicit.
* HostFiles: random-access file riders, directory listing and UTC mtime,
  create/open/rename/delete, explicit flush and close. Exclusive writable
  opens acquire a Java FileLock; shared opens are read-only and open a
  descriptor only for the duration of a read (the WAF may discard static
  response file objects without explicitly closing them). Locks are
  advisory and do not exclude unrelated shared readers. File lengths are
  limited to MAX(INTEGER) by the existing WAF interface.
* Startup: explicit InitHosts and Shutdown. Anonymous blobs still use
  the original memory-file factory, since automatic disk-temp cleanup
  on dropped CP objects has not been ported.
* WebServer: ActionNew/ActionStart/ActionStop, Cycle and explicit close,
  using the unmodified WAF server loop rather than Services scheduling.
  The caller drives cycles at the configured interval; the empty bind
  address defaults to loopback. Errors propagate rather than being silently
  restarted. No GUI browser launch or profiling.

The ServerSmoke test uses these adapters and the original WAF servlet
dispatch, parser, sessions and static-file response; see Tests/JVM.
It is a loopback test fixture, not a production server or AppStartup.
The current original WAF session/authentication protocol has not been
security-audited; do not expose this milestone to untrusted clients.

Remaining: reusable BlackBoxJVM runtime, HostReflect, Meta, Config,
full startup/configuration and original AppMovies runtime/persistence;
optional database/dispatcher adapters.
