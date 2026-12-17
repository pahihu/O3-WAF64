MODULE O3bbDbTest;
IMPORT O3bbStartup, O3bbHostSqlDbOdbc, D := O3hostSqlDb, T := O3baseTypes, F := O3baseFiles, O3hostUtil;
PROCEDURE Run*;
VAR f: D.Factory; c: D.Connection; r: D.ResultSet; a: T.StrArr; b1,b2: D.Blob; w: F.Writer; bytes: ARRAY 4 OF BYTE;
BEGIN
    O3bbHostSqlDbOdbc.Install; f := D.Get("ODBC"); ASSERT(f # NIL);
    c := f.New("Driver=SQLite3;Database=waf-test.sqlite;"); ASSERT(c # NIL,101);
    c.ExecN("create table if not exists t (id integer, txt varchar(50))");
    c.ExecN("delete from t");
    c.ExecN("insert into t values(42,'árvíz')");
    c.Commit;
    r := c.Exec(D.ctForwardOnly,"select id, txt from t"); ASSERT(r # NIL,102);
    r.ReadNext(a); ASSERT(~r.end & (a # NIL) & (a[0]$ = "42") & (a[1]$ = "árvíz"),103);
    r.ReadNext(a); ASSERT(r.end,104); r.Clear;
    c.ExecN("create table if not exists b (x blob, y blob)");
    c.ExecN("delete from b");
    NEW(b1); NEW(b2); b1.AddTail(b2);
    b1.file := F.factory.Temp(); b2.file := F.factory.Temp();
    bytes[0] := 12; bytes[1] := 34; bytes[2] := 56; bytes[3] := 78;
    w := b1.file.WrNew(); w.Block(bytes,0,2);
    w := b2.file.WrNew(); w.Block(bytes,1,3);
    r := c.ExecB(D.ctForwardOnly,"insert into b values(?,?)",b1); ASSERT(r # NIL,105); r.Clear; c.Commit;
    r := c.Exec(D.ctForwardOnly,"select hex(x),hex(y) from b"); ASSERT(r # NIL,106);
    r.ReadNext(a); ASSERT(~r.end & (a[0]$ = "0C22") & (a[1]$ = "22384E"),107);
    r.Clear; c.Close;
    O3hostUtil.out.Str("ODBC SQLite round trip OK"); O3hostUtil.out.Ln
END Run;
END O3bbDbTest.
