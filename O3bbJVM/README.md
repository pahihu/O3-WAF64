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
* Startup: explicit InitHosts and Shutdown. ConfigStd runs the shared
  configuration parser and uses exported CP variables and command lists through
  BlackBoxJVM StdInterpreter and Dialog.Call. Anonymous blobs still use
  the original memory-file factory, since automatic disk-temp cleanup
  on dropped CP objects has not been ported.
* WebServer: ActionNew/ActionStart/ActionStop, Cycle and explicit close,
  using the unmodified WAF server loop rather than Services scheduling.
  The caller drives cycles at the configured interval; the empty bind
  address defaults to loopback. Errors propagate rather than being silently
  restarted. No GUI browser launch or profiling.

* WebDispatcher and Dispatcher: explicit dispatcher lifecycle and console
  launcher for routing HTTP to multiple backends.
* WebClient: outbound HTTP requests with response and failure callbacks on
  the application cycle.
* Command: one-shot operator command interpreter launcher.
* MovieDemo: console launcher for the original AppStartup and AppMovies.
  It runs the standard startup files and drives the server until interrupted
  or the configured run time elapses.
* HostSqlDbJdbc: optional MySQL, MariaDB, PostgreSQL, and embedded H2 adapter
  registered as `JDBC`. It uses driver-managed transactions and prepared BLOB
  bindings. PostgreSQL uses `bytea` for binary values. Forward
  cursors read sequentially. Static and dynamic requests both use
  scroll-insensitive result sets, which support indexed reads and row counts.
  Result sets release their statement on `Clear`, and shutdown rolls back
  uncommitted SQL work before closing the connection.

See [the JVM build and run instructions](../Tests/JVM/README.md).
