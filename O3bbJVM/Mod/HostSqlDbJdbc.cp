(* GPLv3
	Copyright (C) 1998 - 2009, Werner Braun,
			O³ Software GmbH & Co. KG, Germany
			http://www.o3-software.de

	This program is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*)

MODULE O3bbHostSqlDbJdbc;
IMPORT D := O3hostSqlDb, F := O3baseFiles, T := O3baseTypes,
  Log := O3baseLog, J := java_sql, JL := java_lang, U := java_util;
CONST
  copyright* = D.copyright; license* = D.license;
TYPE
  Factory = POINTER TO RECORD (D.Factory) END;
  Connection = POINTER TO RECORD (D.Connection)
    db: J.Connection;
    dialect: INTEGER;
    lastKey: LONGINT
  END;
  Result = POINTER TO RECORD (D.ResultSet)
    con: Connection;
    stmt: J.PreparedStatement;
    data: J.ResultSet;
    columns: D.Columns;
    row: INTEGER
  END;
  Column = POINTER TO RECORD
    name: JL.String;
    typ, maxlen: INTEGER;
    pk, auto: BOOLEAN;
    next: Column
  END;

PROCEDURE Kind(typ: INTEGER): INTEGER;
BEGIN
  CASE typ OF
    J.Types.BIT, J.Types.BOOLEAN: RETURN D.typBool
  | J.Types.TINYINT, J.Types.SMALLINT, J.Types.INTEGER: RETURN D.typInt
  | J.Types.BIGINT: RETURN D.typLong
  | J.Types.REAL, J.Types.FLOAT, J.Types.DOUBLE: RETURN D.typReal
  | J.Types.DECIMAL, J.Types.NUMERIC: RETURN D.typDecimal
  | J.Types.DATE: RETURN D.typDate
  | J.Types.TIME: RETURN D.typTime
  | J.Types.TIMESTAMP: RETURN D.typStamp
  | J.Types.BLOB, J.Types.BINARY, J.Types.VARBINARY, J.Types.LONGVARBINARY:
    RETURN D.typBlob
  | J.Types.CHAR, J.Types.VARCHAR, J.Types.LONGVARCHAR, J.Types.CLOB,
    J.Types.NCHAR, J.Types.NVARCHAR, J.Types.LONGNVARCHAR, J.Types.NCLOB:
    RETURN D.typString
  ELSE RETURN D.typUnknown
  END
END Kind;

PROCEDURE Length(typ, size: INTEGER): INTEGER;
BEGIN
  CASE typ OF
    D.typBool: RETURN 1
  | D.typInt: RETURN 11
  | D.typLong: RETURN 20
  | D.typReal: RETURN 63
  | D.typDecimal: RETURN MAX(21,size+2)
  | D.typDate: RETURN 10
  | D.typTime: RETURN 8
  | D.typStamp: RETURN 23
  ELSE RETURN MAX(0,size)
  END
END Length;

PROCEDURE Copy(s: JL.String; VAR p: T.StrPtr);
  VAR i,n: INTEGER;
BEGIN
  IF s = NIL THEN n := 0 ELSE n := s.length() END;
  IF (p = NIL) OR (LEN(p) <= n) THEN NEW(p,n+1) END;
  FOR i := 0 TO n-1 DO p[i] := s.charAt(i) END;
  p[n] := 0X
END Copy;

PROCEDURE StampText(s: JL.String): JL.String;
  VAR point, n: INTEGER;
BEGIN
  point := s.indexOf(ORD("."));
  IF point < 0 THEN RETURN s END;
  n := s.length()-point-1;
  IF n > 3 THEN RETURN s.substring(0,point+4) END;
  IF n < 3 THEN RETURN s.concat(MKSTR("00").substring(0,3-n)) END;
  RETURN s
END StampText;

PROCEDURE (r: Result) Clear;
  VAR stmt: J.PreparedStatement;
BEGIN
  stmt := r.stmt; r.stmt := NIL; r.data := NIL; r.end := TRUE;
  IF stmt # NIL THEN stmt.close() END
END Clear;

PROCEDURE (r: Result) Connection(): D.Connection;
BEGIN RETURN r.con END Connection;

PROCEDURE (r: Result) Columns(): D.Columns;
BEGIN RETURN r.columns END Columns;

PROCEDURE (r: Result) Rows(): INTEGER;
  VAR n: INTEGER;
BEGIN
  IF (r.data = NIL) OR (r.cursorType = D.ctForwardOnly) THEN RETURN 0 END;
  n := 0;
  IF r.data.last() THEN n := r.data.getRow() END;
  IF r.row < 0 THEN r.data.beforeFirst()
  ELSIF r.end THEN r.data.afterLast()
  ELSE ASSERT(r.data.absolute(r.row+1),100)
  END;
  RETURN n
END Rows;

PROCEDURE (r: Result) ReadB(row: INTEGER; VAR arr: T.StrArr; OUT blob: D.Blob);
  VAR i, typ: INTEGER; present: BOOLEAN; s: JL.String;
      b: D.Blob; bytes: POINTER TO ARRAY OF BYTE; wr: F.Writer;
BEGIN
  ASSERT((row >= 0) & (row < MAX(INTEGER)),20);
  blob := NIL;
  IF r.data = NIL THEN r.end := TRUE; RETURN END;
  IF (arr = NIL) OR (LEN(arr) < r.cols) THEN NEW(arr,r.cols) END;
  T.SaClear(arr);
  IF r.cursorType = D.ctForwardOnly THEN
    ASSERT(row > r.row,21);
    present := ~r.end;
    WHILE present & (r.row < row) DO
      present := r.data.next(); INC(r.row)
    END
  ELSE
    present := r.data.absolute(row+1); r.row := row
  END;
  r.end := ~present;
  IF r.end THEN RETURN END;
  FOR i := 0 TO r.cols-1 DO
    typ := r.columns[i].typ; s := NIL;
    IF typ = D.typBlob THEN
      bytes := r.data.getBytes(i+1);
      NEW(b);
      IF bytes # NIL THEN
        b.file := F.memFactory.Temp(); wr := b.file.WrNew();
        IF LEN(bytes) > 0 THEN wr.Block(bytes,0,LEN(bytes)) END
      END;
      IF blob = NIL THEN blob := b ELSE blob.AddTail(b) END
    ELSIF typ = D.typBool THEN
      IF r.data.getBoolean(i+1) THEN s := MKSTR("1") ELSE s := MKSTR("0") END;
      IF r.data.wasNull() THEN s := NIL END
    ELSE
      s := r.data.getString(i+1);
      IF (s # NIL) & (typ = D.typStamp) THEN s := StampText(s) END
    END;
    Copy(s,arr[i])
  END
END ReadB;

PROCEDURE (r: Result) ReadNextB(VAR arr: T.StrArr; OUT blob: D.Blob);
BEGIN
  IF r.end THEN
    blob := NIL; IF arr # NIL THEN T.SaClear(arr) END
  ELSE r.ReadB(r.row+1,arr,blob)
  END
END ReadNextB;

PROCEDURE CloseDb(db: J.Connection);
BEGIN
  IF ~db.getAutoCommit() THEN db.rollback() END;
  db.close();
RESCUE (x)
  db.close(); THROW(x)
END CloseDb;

PROCEDURE (c: Connection) Close;
  VAR db: J.Connection;
BEGIN
  db := c.db; c.db := NIL;
  IF db # NIL THEN CloseDb(db) END
END Close;

PROCEDURE (c: Connection) Commit;
BEGIN c.db.commit() END Commit;

PROCEDURE (c: Connection) Rollback;
BEGIN c.db.rollback() END Rollback;

PROCEDURE (c: Connection) Dbms(): INTEGER;
BEGIN RETURN c.dialect END Dbms;

PROCEDURE Bind(r: Result; pos: INTEGER; blob: D.Blob);
  VAR n, count: INTEGER; bytes: POINTER TO ARRAY OF BYTE; rd: F.Reader;
BEGIN
  IF blob.file = NIL THEN
    IF r.con.dialect = D.dbPostgres THEN r.stmt.setNull(pos,J.Types.BINARY)
    ELSE r.stmt.setNull(pos,J.Types.BLOB)
    END;
    RETURN
  END;
  n := blob.file.Len();
  IF n = 0 THEN bytes := MKSTR("").getBytes()
  ELSE
    NEW(bytes,n); rd := blob.file.RdNew(); rd.Block(bytes,0,n,count);
    ASSERT(count = n,100)
  END;
  r.stmt.setBytes(pos,bytes)
END Bind;

PROCEDURE GeneratedKey(rs: J.ResultSet): LONGINT;
  VAR obj: JL.Object; meta: J.ResultSetMetaData; i,n: INTEGER; key: LONGINT;
BEGIN
  key := 0;
  IF rs.next() THEN
    (* pgJDBC may return every column of the inserted row. The identity
       column need not be the first column in the table. *)
    meta := rs.getMetaData(); n := meta.getColumnCount(); i := 1;
    WHILE (i <= n) & ~meta.isAutoIncrement(i) DO INC(i) END;
    IF n = 1 THEN i := 1 END;
    IF i <= n THEN
      obj := rs.getObject(i);
      IF obj IS JL.Number THEN key := obj(JL.Number).longValue() END
    END
  END;
  rs.close(); RETURN key
RESCUE (x)
  rs.close(); THROW(x)
END GeneratedKey;

PROCEDURE Execute(r: Result; cursorType: INTEGER; IN statement: ARRAY OF CHAR; blob: D.Blob): D.ResultSet;
  VAR meta: J.ResultSetMetaData; cursor,i,pos: INTEGER; sql, trimmed: JL.String;
      generatedKey: BOOLEAN;
BEGIN
  ASSERT(cursorType IN {D.ctForwardOnly..D.ctDynamic},20);
  IF statement = "" THEN RETURN NIL END;
  r.cursorType := cursorType; r.row := -1;
  sql := MKSTR(statement$); trimmed := sql.trim();
  (* H2 and pgJDBC supply keys on the INSERT statement. SELECTs still use
     the caller's cursor type, including scrollable WAF search results. *)
  generatedKey := (r.con.dialect IN {D.dbH2,D.dbPostgres}) &
                  trimmed.regionMatches(TRUE,0,MKSTR("insert"),0,6);
  IF generatedKey THEN
    r.stmt := r.con.db.prepareStatement(sql,J.Statement.RETURN_GENERATED_KEYS)
  ELSE
    IF cursorType = D.ctForwardOnly THEN cursor := J.ResultSet.TYPE_FORWARD_ONLY
    ELSE cursor := J.ResultSet.TYPE_SCROLL_INSENSITIVE
    END;
    r.stmt := r.con.db.prepareStatement(sql,cursor,J.ResultSet.CONCUR_READ_ONLY)
  END;
  pos := 1;
  WHILE blob # NIL DO Bind(r,pos,blob); INC(pos); blob := blob.Next() END;
  r.end := ~r.stmt.execute();
  IF ~r.end THEN
    r.data := r.stmt.getResultSet(); meta := r.data.getMetaData();
    r.cols := meta.getColumnCount(); NEW(r.columns,r.cols);
    FOR i := 0 TO r.cols-1 DO
      Copy(meta.getColumnLabel(i+1),r.columns[i].name);
      r.columns[i].typ := Kind(meta.getColumnType(i+1));
      r.columns[i].maxlen := Length(r.columns[i].typ,meta.getPrecision(i+1));
      r.columns[i].auto := meta.isAutoIncrement(i+1)
    END
  ELSIF generatedKey THEN
    r.con.lastKey := GeneratedKey(r.stmt.getGeneratedKeys())
  END;
  RETURN r
RESCUE (x)
  r.Clear; THROW(x)
END Execute;

PROCEDURE (c: Connection) ExecB(cursorType: INTEGER; IN statement: ARRAY OF CHAR; blob: D.Blob): D.ResultSet;
  VAR r: Result;
BEGIN
  NEW(r); r.con := c;
  RETURN Execute(r,cursorType,statement,blob)
END ExecB;

PROCEDURE LastKey(stmt: J.Statement): LONGINT;
  VAR rs: J.ResultSet; value: LONGINT;
BEGIN
  rs := stmt.executeQuery(MKSTR("select last_insert_id()"));
  value := 0;
  IF rs.next() THEN value := rs.getLong(1) END;
  stmt.close(); RETURN value
RESCUE (x)
  stmt.close(); THROW(x)
END LastKey;

PROCEDURE (c: Connection) LastAutoVal(): LONGINT;
BEGIN
  IF c.dialect IN {D.dbH2,D.dbPostgres} THEN RETURN c.lastKey END;
  RETURN LastKey(c.db.createStatement())
END LastAutoVal;

PROCEDURE ReadColumns(rs: J.ResultSet; name: JL.String; OUT n: INTEGER): Column;
  VAR head,tail,col: Column;
BEGIN
  n := 0; head := NIL; tail := NIL;
  WHILE rs.next() DO
    (* JDBC interprets underscores and percent signs in metadata patterns. *)
    IF name.equals(rs.getString(MKSTR("TABLE_NAME"))) THEN
      NEW(col); col.name := rs.getString(MKSTR("COLUMN_NAME"));
      col.typ := Kind(rs.getInt(MKSTR("DATA_TYPE")));
      col.maxlen := Length(col.typ,SHORT(MIN(LONG(MAX(INTEGER)),rs.getLong(MKSTR("COLUMN_SIZE")))));
      col.auto := MKSTR("YES").equals(rs.getString(MKSTR("IS_AUTOINCREMENT")));
      IF head = NIL THEN head := col ELSE tail.next := col END;
      tail := col; INC(n)
    END
  END;
  rs.close(); RETURN head
RESCUE (x)
  rs.close(); THROW(x)
END ReadColumns;

PROCEDURE ReadKeys(rs: J.ResultSet; head: Column);
  VAR key: JL.String; col: Column;
BEGIN
  WHILE rs.next() DO
    key := rs.getString(MKSTR("COLUMN_NAME")); col := head;
    WHILE (col # NIL) & ~col.name.equals(key) DO col := col.next END;
    IF col # NIL THEN col.pk := TRUE END
  END;
  rs.close();
RESCUE (x)
  rs.close(); THROW(x)
END ReadKeys;

PROCEDURE (c: Connection) TableColumns(IN tableName: ARRAY OF CHAR): D.Columns;
  VAR meta: J.DatabaseMetaData; catalog,schema,name: JL.String; col: Column;
      cols: D.Columns; i,n: INTEGER;
BEGIN
  catalog := c.db.getCatalog(); name := MKSTR(tableName$); meta := c.db.getMetaData();
  schema := NIL;
  IF c.dialect IN {D.dbH2,D.dbPostgres} THEN
    schema := c.db.getSchema();
    IF meta.storesUpperCaseIdentifiers() THEN name := name.toUpperCase(U.Locale.ROOT)
    ELSIF meta.storesLowerCaseIdentifiers() THEN name := name.toLowerCase(U.Locale.ROOT)
    END
  END;
  col := ReadColumns(meta.getColumns(catalog,schema,name,NIL),name,n);
  IF n = 0 THEN RETURN NIL END;
  ReadKeys(meta.getPrimaryKeys(catalog,schema,name),col);
  NEW(cols,n);
  FOR i := 0 TO n-1 DO
    Copy(col.name,cols[i].name); cols[i].typ := col.typ; cols[i].maxlen := col.maxlen;
    cols[i].auto := col.auto; cols[i].pk := col.pk; col := col.next
  END;
  RETURN cols
END TableColumns;

PROCEDURE TableNames(rs: J.ResultSet): T.StrArr;
  VAR names: T.StrArr; n: INTEGER;
BEGIN
  names := NIL; n := 0;
  WHILE rs.next() DO
    IF names = NIL THEN NEW(names,16)
    ELSIF LEN(names) = n THEN T.SaResize(names,n*2)
    END;
    Copy(rs.getString(MKSTR("TABLE_NAME")),names[n]); INC(n)
  END;
  rs.close();
  IF n > 0 THEN T.SaResize(names,n) END;
  RETURN names
RESCUE (x)
  rs.close(); THROW(x)
END TableNames;

PROCEDURE (c: Connection) Tables(): T.StrArr;
  VAR meta: J.DatabaseMetaData; kinds: ARRAY 1 OF JL.String; schema: JL.String;
BEGIN
  schema := NIL; kinds[0] := MKSTR("TABLE");
  IF c.dialect IN {D.dbH2,D.dbPostgres} THEN schema := c.db.getSchema() END;
  IF c.dialect = D.dbH2 THEN kinds[0] := MKSTR("BASE TABLE") END;
  meta := c.db.getMetaData();
  RETURN TableNames(meta.getTables(c.db.getCatalog(),schema,MKSTR("%"),kinds))
END Tables;

PROCEDURE Connect(c: Connection; url: JL.String): D.Connection;
  VAR user,password,product,catalog: JL.String; meta: J.DatabaseMetaData;
BEGIN
  user := JL.System.getenv(MKSTR("O3_WAF_DB_USER"));
  password := JL.System.getenv(MKSTR("O3_WAF_DB_PASSWORD"));
  IF (user = NIL) & (password = NIL) THEN c.db := J.DriverManager.getConnection(url)
  ELSE c.db := J.DriverManager.getConnection(url,user,password)
  END;
  meta := c.db.getMetaData(); product := meta.getDatabaseProductName(); catalog := c.db.getCatalog();
  IF product.equalsIgnoreCase(MKSTR("H2")) THEN c.dialect := D.dbH2
  ELSIF product.equalsIgnoreCase(MKSTR("PostgreSQL")) THEN c.dialect := D.dbPostgres
  ELSIF product.equalsIgnoreCase(MKSTR("MariaDB")) OR product.equalsIgnoreCase(MKSTR("MySQL")) THEN
    c.dialect := D.dbMySql
  END;
  IF (catalog = NIL) OR (catalog.length() = 0) OR (c.dialect = 0) THEN
    c.Close; RETURN NIL
  END;
  IF c.dialect = D.dbPostgres THEN c.ExecN("set standard_conforming_strings = on") END;
  c.db.setAutoCommit(FALSE);
  RETURN c
RESCUE (x)
  c.Close;
  IF x IS J.SQLException THEN
    IF c.log # NIL THEN c.log.Error("O3bbHostSqlDbJdbc.New","JDBC connection failed") END;
    RETURN NIL
  END;
  THROW(x)
END Connect;

PROCEDURE (f: Factory) New(IN connectionString: ARRAY OF CHAR): D.Connection;
  VAR c: Connection; url: JL.String;
BEGIN
  url := MKSTR(connectionString$);
  IF ~url.startsWith(MKSTR("jdbc:mariadb:")) & ~url.startsWith(MKSTR("jdbc:mysql:")) &
     ~url.startsWith(MKSTR("jdbc:h2:file:")) & ~url.startsWith(MKSTR("jdbc:postgresql:")) THEN
    RETURN NIL
  END;
  NEW(c); c.log := f.log;
  RETURN Connect(c,url)
END New;

PROCEDURE Install*;
  VAR f: Factory;
BEGIN
  IF D.Get("JDBC") = NIL THEN NEW(f); f.log := Log.log; D.Add(f,"JDBC") END
END Install;

END O3bbHostSqlDbJdbc.
