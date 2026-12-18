# Headless JVM port

Use Python 3.9+ and the pahihu/gpcp-JVM checkout. From O3-WAF64:

    python3 Tests/JVM/test_build_jvm.py
    python3 build-jvm.py --gpcp ../gpcp-JVM --stage shared --output Builds/jvm

The output directory must be new (choose another path for a repeated run).

- `--stage extract`: UTF-8 source mirrors and dependencies.json without Java.
- `--stage smoke` (default): original O3baseConst, O3baseCrypt and
  FoundationSmoke with the unmodified compiler.
- `--stage base`: compile O3base and the concrete JVM utility, socket and
  filesystem adapters, and run their smoke tests.
- `--stage shared`: compile the shared framework, JVM adapters and original
  AppStartup and AppMovies. Run the smoke tests and the original movie
  application over loopback HTTP with a disposable copy of its object files.

GPCP's byte-oriented scanner does not decode UTF-8. Compilation inputs are
ASCII, with non-ASCII string contents represented by the compiler's existing
escaped string syntax. UTF-8 originals remain in the utf8 output directory.
The checked JVM adaptations in jvm_compat.py preserve the original ODCs.

## Run the movie demo

From the repository root, after the shared build above, create a working
directory for the demo. Startup reads and compacts the files in
`App/Objects` within this directory.

    export JROOT="$(cd ../gpcp-JVM && pwd)"
    mkdir Builds/jvm-demo && cp -R App Builds/jvm-demo/
    cd Builds/jvm-demo
    java -Djava.awt.headless=true -cp "../jvm/classes:$JROOT/libs" CP.O3bbMovieDemo.O3bbMovieDemo

On Windows, use `;` between the classpath entries. Open
[http://127.0.0.1:8000/](http://127.0.0.1:8000/) and use `Admin` / `Admin`
for the supplied demo data. The launcher prints the actual port. Press
Ctrl+C to stop, or pass a positive number of seconds after the class name
for an automatically timed run.

The loader reads `ConfigPre.txt`, `Config.txt`, then `ConfigPost.txt`
from the working directory. When there is no top-level `ConfigPost.txt`,
it uses the supplied `App/ConfigPost.txt` to call `AppStartup.Start`.
Use the original `key value` syntax for exported variables and
`Module.Command`, `Module.Command()` or `Module.Command(arguments)`
for exported procedures. Use semicolons for command lists.
The JVM loader supports variable and array paths, and uses the original
configuration parser for comments and quoted values. Enclose a command
key containing whitespace or # in the opposite quote character to any
strings in the command.
To choose a single port, for example, put the following in `Config.txt`.

    AppStartup.httpPort 8080
    AppStartup.httpPortMax 8080

## BlackBox command interpreter

After the shared build, execute a trusted local operator command from the
demo working directory:

    java -Djava.awt.headless=true -cp "../jvm/classes:$JROOT/libs" CP.O3bbCommand.O3bbCommand 'O3bbStartup.ConfigStd; AppStartup.Run(30)'

This explicitly reads the standard configuration, starts the original
application, serves for 30 seconds, then shuts down. Unlike the normal
movie launcher, the command launcher does not read startup configuration
implicitly. It initializes the host adapters and exits after the command
list finishes. The process returns the interpreter error code on an
invalid command.

From CP code, import Dialog and StdInterpreter, call StdInterpreter.Install
(or O3bbStartup.InitHosts), then use Dialog.Call(command, errorMessage, res).
An empty errorMessage suppresses diagnostics. The interpreter supports:

- Qualified exported standalone procedures without a return value;
  optional parentheses and ordered semicolon-separated calls.
- Signed decimal INTEGER literals, uppercase hexadecimal with H suffix
  (e.g. 0FFFFFFFFH = -1), and radix notation such as 101%2.
- Decimal real literals (e.g. 1.25), TRUE and FALSE, and single, double
  or backtick quoted strings, including Unicode and separators.
- Checked conversion of integer literals to BYTE, SHORTINT, LONGINT,
  REAL and exactly representable SHORTREAL; real literals to REAL or
  exactly representable SHORTREAL; strings to value/IN ARRAY OF CHAR.

VAR/OUT parameters, results, record methods, SET and CHAR literals,
general CP expressions and arbitrary Java members are not supported.
Calls stop at the first error; preceding calls are not rolled back.
Invoked procedure exceptions propagate. Error codes follow the original
BlackBox interpreter (1 module not found, 7 command not found, 16 syntax
error, 26 incompatible parameters, etc.). Limits: 100 arguments per call,
254 characters per quoted string, 8190 characters on the shell launcher.
GUI-specific view deposition, translated dialog messages, and native
OCF loading are not part of this headless implementation.

Commands are trusted administrative inputs; do not expose Dialog.Call
or the command launcher to unauthenticated HTTP requests.

## Use a SQL database

Create a dedicated MySQL or MariaDB database with the `utf8mb4` character
set. Give the app account permission to read and write its tables and to
create tables, add columns, and create indexes. Use InnoDB as the default
storage engine.
The original SQL object store creates the schema and the Admin account
on first startup. The SQL demo starts with an empty movie and genre
collection. Add genres through the movie application's Genres page
before adding movies.

Add a JDBC driver JAR to the JVM classpath and add the URL to the demo's
`Config.txt`, for example.

    AppStartup.jdbcUrl 'jdbc:mariadb://127.0.0.1:3306/waf'

Use MariaDB Connector/J 3.5.x for Java 8 or 11, or a driver release
compatible with your JVM. A `jdbc:mysql:` URL requires a driver handling
that scheme. Set `O3_WAF_DB_USER` and `O3_WAF_DB_PASSWORD` in the
environment. Set `O3_WAF_ADMIN_PASSWORD` to the application's initial
Admin password. Keep setting it for SQL startup. An existing Admin
account retains its password.

    java -Djava.awt.headless=true -cp "../jvm/classes:$JROOT/libs:/path/to/jdbc-driver.jar" CP.O3bbMovieDemo.O3bbMovieDemo

Run the optional SQL regression against an **empty disposable database**.
The adapter witness creates and drops its own test table. The HTTP test
creates the demo schema and leaves the test data in that database.
Use a fresh database for each run. Keep the JDBC credentials and admin
password in the same environment variables as for the demo.

    export O3_WAF_TEST_JDBC_URL='jdbc:mariadb://127.0.0.1:3306/waf_test'
    python3 build-jvm.py --stage shared --output Builds/jvm-jdbc --jdbc-driver /path/to/jdbc-driver.jar

## Use PostgreSQL with pgJDBC

Create a UTF-8 PostgreSQL database and a dedicated schema owned by the
application role. The app creates and upgrades its own tables, indexes,
and identity sequences in the current schema. Set the role's credentials
in `O3_WAF_DB_USER` and `O3_WAF_DB_PASSWORD`. Set
`O3_WAF_ADMIN_PASSWORD` for the movie application's Admin account.

Put a PostgreSQL JDBC URL in the demo working directory's `Config.txt`.
The `currentSchema` parameter selects the schema used for SQL and
metadata lookup.

    AppStartup.jdbcUrl 'jdbc:postgresql://127.0.0.1:5432/waf?currentSchema=waf'

Add the pgJDBC JAR to the JVM classpath.

    java -Djava.awt.headless=true -cp "../jvm/classes:$JROOT/libs:/path/to/postgresql.jar" CP.O3bbMovieDemo.O3bbMovieDemo

For the regression suite, use a fresh, empty schema and set the same
environment variables as for the demo. From the repository root, run:

    export O3_WAF_TEST_JDBC_URL='jdbc:postgresql://127.0.0.1:5432/waf_test?currentSchema=waf'
    python3 build-jvm.py --stage shared --output Builds/jvm-postgres --jdbc-driver /path/to/postgresql.jar

The demo creates the Admin account and starts with an empty movie and
genre collection. The test leaves its demo tables in the selected schema.

## Use an embedded H2 database

H2 runs inside the WAF JVM. Use Java 11 or later and add the H2 JAR
to the runtime classpath. In the demo working directory, set
`AppStartup.jdbcUrl` in `Config.txt`.

    AppStartup.jdbcUrl 'jdbc:h2:file:./waf'

Set `O3_WAF_ADMIN_PASSWORD` as for the other SQL backends. If the H2
database uses JDBC credentials, set `O3_WAF_DB_USER` and
`O3_WAF_DB_PASSWORD`. Those credentials are separate from the movie
application's Admin account.

    java -Djava.awt.headless=true -cp "../jvm/classes:$JROOT/libs:/path/to/h2.jar" CP.O3bbMovieDemo.O3bbMovieDemo

This example stores data in `waf.mv.db` in the working directory. On
first start, the app creates the schema and the Admin account. The
movie and genre collections start empty. The port uses H2's native
SQL dialect and scrollable JDBC results.

To run the JDBC witness and the movie HTTP regression on H2, use a
fresh absolute database path and run the shared build from the
repository root. The test leaves the database file and its demo data
at the path you supply.

    export O3_WAF_TEST_JDBC_URL="jdbc:h2:file:$PWD/Builds/waf-h2-test"
    python3 build-jvm.py --stage shared --output Builds/jvm-h2 --jdbc-driver /path/to/h2.jar

## Run the HTTP dispatcher

After a shared build, run the launcher from the repository root with a
listen port followed by one or more backend host and port pairs.

    java -Djava.awt.headless=true -cp "Builds/jvm/classes:$JROOT/libs" CP.O3bbDispatcher.O3bbDispatcher 8080 127.0.0.1 8000 127.0.0.1 8001

The launcher binds to loopback. Requests can then be made to port 8080.
The dispatcher assigns new source IPs to the backend with the fewest
active assignments and keeps that assignment until it expires. It uses
a separate upstream connection per request and supports downstream
keep-alive, HEAD, Content-Length, and close-delimited upstream responses.
It handles plain HTTP and rejects transfer-encoded messages and protocol
upgrades. Press Ctrl+C to stop.

When embedding the dispatcher, call `O3bbStartup.InitHosts`, start
`O3bbWebDispatcher.ActionStart`, and add backends with
`O3bbWebDispatcher.action.d.AddServer`. Drive `O3bbStartup.Cycle` on
the application thread and finish with `O3bbStartup.Shutdown`. The
dispatcher uses cycles for its idle, upstream inactivity, and affinity
timeouts. The default launcher interval is 50 milliseconds.

Applications can send outbound HTTP requests with
`O3bbWebClient.Send(request, client, timeout)`. The timeout is in
seconds. The application cycle delivers responses to `Client.Do`
and failures to `Client.Error`. Shutdown closes outstanding requests.

## Regression tests

- FoundationSmoke: Base64 and Unicode.
- WebBaseSmoke: signed hexadecimal limits, string sets, HTML attributes,
  CSV CRLF and URL query decoding.
- AnyPtrSmoke: OUT/VAR ANYPTR and verifier frames for local ANYPTR.
- HostUtilSmoke: local and UTC timestamps, monotonic ticks, stdout/stderr.
- HostNetSmoke: nonblocking loopback, binary byte ranges, bind conflict,
  invalid port, EOF and explicit close.
- HostFilesSmoke: random access, independent riders, lock conflict,
  read-only reopen, file and directory listings, dates, rename/delete,
  temporary file creation and explicit close.
- ServerSmoke / jvm_http_test.py: real HTTP GET, POST form decoding,
  session reuse, binary static-file delivery, HEAD, sequential keep-alive,
  split request headers, 404, missing Host 400, request logs and shutdown.
- DispatchSmoke / jvm_dispatch_test.py: real HTTP through the dispatcher
  and standalone launcher, backend selection and affinity expiry, binary
  forwarding, HEAD, pipelining, backend failures, and outbound client
  callbacks for success, timeout, and invalid or incomplete responses.

- ReflectSmoke: inherited exported fields, read-only and hidden fields,
  SET including bit 31, scalar writes, character arrays, nested arrays
  and records, named pointer construction, ClearFields, module variable
  paths, date/time conversion, and exported command lookup and invocation.
- AppReflectionSmoke: initializes original O3stdWebUser and AppMovies after
  host startup, creates registered Movie and User objects, checks actual
  allocated movie fields and qualified type names.

- jvm_movie_test.py: real HTTP through the original AppStartup, bundled
  assets and objects, missing and incorrect credentials, login with the
  demo credentials, and movie creation, search, update and confirmed deletion.
  Fresh JVM processes verify that creation, updates and deletions persist.
- JdbcSmoke: SQL metadata and generated IDs, Unicode text, SQL NULL and
  empty BLOBs, sequential and indexed reads, commit and rollback.
  With the JDBC test options, the HTTP suite also exercises schema
  creation, authentication and CRUD against the SQL object store.

Each HTTP test picks an available loopback port. GPCP has no module CLOSE
section. The launcher explicitly closes the listener, log and object store.
The legacy demo is intended for local use with the supplied credentials.
