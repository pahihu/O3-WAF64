MODULE JdbcSmoke;
IMPORT CPmain, Console, ProgArgs, O3bbStartup,
  D := O3hostSqlDb, F := O3baseFiles, T := O3baseTypes;

VAR url: ARRAY 1024 OF CHAR; factory: D.Factory; con: D.Connection;
    r: D.ResultSet; cols: D.Columns; arr: T.StrArr;
    b, empty, missing, read: D.Blob; bytes, copy: ARRAY 4 OF BYTE;
    count: INTEGER; w: F.Writer; rd: F.Reader;

BEGIN
  ProgArgs.GetEnvVar("O3_WAF_TEST_JDBC_URL",url);
  ASSERT(url # "",20);
  O3bbStartup.InitHosts;
  factory := D.Get("JDBC"); ASSERT(factory # NIL);
  ASSERT(factory.New("jdbc:unsupported:unused") = NIL);
  con := factory.New(url); ASSERT(con # NIL);
  ASSERT(con.Dbms() = D.dbMySql);
  (* Refuse to run against an existing application database. *)
  ASSERT(con.Tables() = NIL,101);
  con.ExecN("create table waf_jdbc_smoke (id bigint auto_increment primary key,"
      + " txt varchar(50), mark boolean, stamp datetime(6), x longblob, y blob, z blob)");
  cols := con.TableColumns("waf_jdbc_smoke");
  ASSERT((cols # NIL) & (LEN(cols) = 7));
  ASSERT((cols[0].name$ = "id") & (cols[0].typ = D.typLong) & cols[0].pk & cols[0].auto);
  ASSERT((cols[1].name$ = "txt") & (cols[1].typ = D.typString) & (cols[1].maxlen = 50));
  ASSERT(cols[4].typ = D.typBlob);
  ASSERT(con.TableColumns("waf_jdbc_missing") = NIL);
  arr := con.Tables(); ASSERT((LEN(arr) = 1) & (arr[0]$ = "waf_jdbc_smoke"));

  NEW(b); NEW(empty); NEW(missing);
  b.AddTail(empty); b.AddTail(missing);
  b.file := F.memFactory.Temp(); empty.file := F.memFactory.Temp();
  bytes[0] := 0; bytes[1] := -1; bytes[2] := 42; bytes[3] := -128;
  w := b.file.WrNew(); w.Block(bytes,0,LEN(bytes));
  r := con.ExecB(D.ctForwardOnly,"insert into waf_jdbc_smoke (txt,mark,stamp,x,y,z)"
      + " values ('árvíz 日本語',true,'2026-12-17 01:02:03.123456',?,?,?)",b);
  r.Clear; r.Clear;
  ASSERT(con.LastAutoVal() = 1);
  con.ExecN("insert into waf_jdbc_smoke (txt,mark) values ('',null)");
  con.Commit;
  con.ExecN("insert into waf_jdbc_smoke (txt) values ('rolled back')");
  con.Rollback;
  con.ExecN("insert into waf_jdbc_smoke (txt) values ('closed without commit')");
  con.Close;
  con := factory.New(url); ASSERT(con # NIL);

  r := con.Exec(D.ctStatic,"select txt as title, mark, stamp, x, y, z from waf_jdbc_smoke order by id");
  ASSERT(r.Rows() = 2);
  cols := r.Columns(); ASSERT(cols[0].name$ = "title");
  r.Read(1,arr); ASSERT(~r.end & (arr[0]$ = "") & (arr[1]$ = ""));
  ASSERT(r.Rows() = 2);
  r.ReadNext(arr); ASSERT(r.end);
  r.ReadB(0,arr,read);
  ASSERT(~r.end & (arr[0]$ = "árvíz 日本語") & (arr[1]$ = "1") & (arr[2]$ = "2026-12-17 01:02:03.123"));
  ASSERT((read # NIL) & (read.file.Len() = 4));
  rd := read.file.RdNew(); rd.Block(copy,0,4,count);
  ASSERT((count = 4) & (copy[0] = 0) & (copy[1] = -1) & (copy[2] = 42) & (copy[3] = -128));
  read := read.Next(); ASSERT((read # NIL) & (read.file # NIL) & (read.file.Len() = 0));
  read := read.Next(); ASSERT((read # NIL) & (read.file = NIL) & (read.Next() = NIL));
  r.Clear;

  r := con.Exec(D.ctForwardOnly,"select txt from waf_jdbc_smoke order by id");
  r.ReadNext(arr); ASSERT(~r.end & (arr[0]$ = "árvíz 日本語"));
  r.ReadNext(arr); ASSERT(~r.end & (arr[0]$ = ""));
  r.ReadNext(arr); ASSERT(r.end); r.Clear;
  con.ExecN("drop table waf_jdbc_smoke");
  con.Close; con.Close;
  Console.WriteString("O3 JVM JDBC metadata, Unicode, BLOBs, cursors and transactions OK");
  Console.WriteLn
END JdbcSmoke.
