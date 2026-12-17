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

MODULE O3bbHostSqlDbOdbc;		(* äöüßÄÖÜ *)
(** Implementation of O3hostSqlDb using ODBC 3.5
	This implementation tries to support unixODBC for usage with the Wine Windows Emulator
	It tries to support maximum interoperability between Databases
 *)
(** ToDo
Connection
	TableColumns support for Columns.auto

Workarounds, check from time to time
	ResultSet.GetData
*)
(* History
2009-08-16	wb
2009-05-05	wb	Connection.Dbms modified
2008-09-27	wb	ResultSet.Columns now caches
2008-07-26	wb	LastAutoVal modified, ResultSet.Rows modified
2008-07-23	wb	framework changes
2008-07-18	wb	adaption to modified O3hostSqlDb
2008-07-02	wb	ResultSet.GetData bug removed
2008-06-22	wb	Connection.ExecBlob small bug fixed, adaption to modified HSqlDb
2008-06-21	wb	adaption to modified Blob
2008-06-20	wb	ResultSet.Read / ReadBlob / ReadNext / GetData modified for Blob-Support (untested)
2008-06-04	wb	ResultSet.FINALIZE modified
2008-06-02	wb	debugging ... no bug here
2008-05-17	wb	debugging code removed
2008-04-22	wb	Blob support changed
2008-04-21	wb	Connection.ExecBlob added
2008-04-08	wb	debugging going on again
2008-04-02	wb	ResultSet.FINALIZE modified for debugging, again
2008-03-27	wb	still contains some debugging-code
2008-03-26	wb	Debugging, ResultSet.Finalize modified, Reconnect disabled for the moment
2008-03-20	wb	Debugging, ResultSet.Fetch modified
2008-03-19	wb	MS-Sql-Server Problems with forward-only-cursor
2008-03-14	wb	Connection.Exec made more verbose
2008-03-12	wb	Debugging, ResultSet.GetData modified for long-data / blobs
2008-03-11	wb	Connection.Exec modified for Success_with_info
				ResultSet.Finalize debugged
2008-03-09	wb	Connection.reconnect and procs added
				Connection.LastAutoVal modified
2008-02-29	wb	ResultSet.Rows bug removed
2008-02-27	wb	Connection.TableColumns extended
				modified cursors
2008-02-26	wb	Connection Dbms + AutoVal added
2008-02-25	wb	support for MS-SQL-Server Support added
2008-02-04	wb	Connection.Exec Debug-Logging of statement added
2008-01-23	wb	Connection.ColTyp removed, adaption to modified O3hostSqlDb
2008-01-21	wb	OMS provided a new Kernel, which resolves the FINALIZE bug,
				ResultSet.Finalize is uncommented and works as supposed
2008-01-08	wb	extended Debug-Message in Result-Set Finalize
2008-01-04	wb	small modifications
2008-01-03	wb	Debugging
2007-11-21	wb	modifications, res # SQL-Success not HALT but ELSE
2007-11-20	wb	Connection.Exec modified
2007-11-19	wb	Probleme mit ResultSet.Finalize (NIL dereference), FreeHandle Aufrufe modifiziert
2007-11-05	wb	Connection.TableColumns modifiziert
2007-11-02	wb	Connection.ColTyp implemented
2007-10-07	wb	ResultSet.Rows now inherited from O3hostSqlDb
				ResultSet.FetchNext MySQL / UnixODBC bug workaround
				ResultSet.Rows debugging
				Removed HALT after calls to Diag ... this can be done better using log.errorHalt
2007-09-04	wb	ResultSet.cursorType now inherited from O3hostSqlDb
2007-08-09	wb	adaption to modified HSqlDb
2007-08-06	wb	adaption to modified Types
2007-06-18	wb	Factory now subtype of OdbcFactory
2007-06-15	wb	Connection.Exec now with cursor-type
2007-06-15	wb	complete rework finished
*)
(* Documentation
	Information is mostly taken from unixODBC
	/usr/include/sql.h, sqlext.h
*)
IMPORT
	Files := O3baseFiles,
	Log := O3baseLog,
	Strings := O3baseStrings,
	Types := O3baseTypes,
	HSqlDb := O3hostSqlDb,
	SYSTEM,
	Ws := O3bbOdbc;

CONST
	copyright* = Types.copyright;
	license* = Types.license;
	module = "O3bbHostSqlDbOdbc";

TYPE
	Factory* = POINTER TO LIMITED RECORD (HSqlDb.Factory)
		env : Ws.HENV;		(* ODBC environment *)
		numCon : INTEGER;		(* Number of connections *)
	END;

	Connection* = POINTER TO LIMITED RECORD (HSqlDb.Connection)
		connStr : POINTER TO ARRAY OF CHAR;		(* Connection-String, needed for Reconnect *)
		factory : Factory;
		dbc : Ws.HDBC;					(* Database Connection *)
		ca1, ca2 : ARRAY 3 OF SET;		(* Cursor-Attributes, index determined by HSqlDb.ctXXX *)
		dbms : INTEGER;					(* Cached Result of Connection.Dbms() *)
		reconnect* : BOOLEAN;			(* Connection tries to reconnect to the database, when a connection loss occurs *)
	END;

	ResultSet = POINTER TO LIMITED RECORD (HSqlDb.ResultSet)
		con : Connection;
		stmt : Ws.HSTMT;			(* ODBC Statement Data-Structure *)
		row : INTEGER;				(* The actual row *)
		columns : HSqlDb.Columns; (* rs.Columns() *)
        buffers: POINTER TO ARRAY OF POINTER TO ARRAY OF BYTE;
        lengths: POINTER TO ARRAY OF LONGINT;
	END;

VAR unix* : BOOLEAN;	(* TRUE = legacy narrow SQL_C_CHAR fallback; FALSE = UTF-16 *)

PROCEDURE ColCp2Odbc (typ : INTEGER) : INTEGER;
(* CP-Type as defined in O3hostSqlDb --> ODBC SQL Data Type *)
	BEGIN
		CASE typ OF
			HSqlDb.typBool : RETURN Ws.SQL_BIT
		|	HSqlDb.typInt : RETURN Ws.SQL_INTEGER
		|	HSqlDb.typLong : RETURN Ws.SQL_BIGINT
		|	HSqlDb.typReal : RETURN Ws.SQL_DOUBLE
		|	HSqlDb.typString : RETURN Ws.SQL_VARCHAR
		|	HSqlDb.typDecimal : RETURN Ws.SQL_DECIMAL
		|	HSqlDb.typDate : RETURN Ws.SQL_TYPE_DATE
		|	HSqlDb.typTime : RETURN Ws.SQL_TYPE_TIME
		|	HSqlDb.typStamp : RETURN Ws.SQL_TYPE_TIMESTAMP
		|	HSqlDb.typBlob : RETURN Ws.SQL_VARBINARY
		ELSE RETURN 0
		END;
	END ColCp2Odbc;

PROCEDURE ColOdbc2Cp (typ : INTEGER) : INTEGER;
(* ODBC SQL Data Type --> CP-Type as defined in O3hostSqlDb *)
	BEGIN
		CASE typ OF
			Ws.SQL_BIT :
			RETURN HSqlDb.typBool
		|	Ws.SQL_SMALLINT, Ws.SQL_INTEGER, Ws.SQL_TINYINT :
			RETURN HSqlDb.typInt
		|	Ws.SQL_BIGINT :
			RETURN HSqlDb.typLong
		|	Ws.SQL_REAL, Ws.SQL_FLOAT, Ws.SQL_DOUBLE :
			RETURN HSqlDb.typReal
		|	Ws.SQL_CHAR, Ws.SQL_VARCHAR, Ws.SQL_LONGVARCHAR,
			Ws.SQL_WCHAR, Ws.SQL_WVARCHAR, Ws.SQL_WLONGVARCHAR :
			RETURN HSqlDb.typString
		|	Ws.SQL_DECIMAL, Ws.SQL_NUMERIC :
			RETURN HSqlDb.typDecimal
		|	Ws.SQL_DATE, Ws.SQL_TYPE_DATE :
			RETURN HSqlDb.typDate
		|	Ws.SQL_TIME, Ws.SQL_TYPE_TIME :
			RETURN HSqlDb.typTime
		|	Ws.SQL_TIMESTAMP, Ws.SQL_TYPE_TIMESTAMP :
			RETURN HSqlDb.typStamp
		|	Ws.SQL_BINARY, Ws.SQL_VARBINARY, Ws.SQL_LONGVARBINARY :
			RETURN HSqlDb.typBlob
		ELSE
			RETURN HSqlDb.typUnknown;
		END
	END ColOdbc2Cp;

PROCEDURE DiagLog (log : Log.Log; retcode, handleType : SHORTINT; handle : SYSTEM.ADDRESS);
(* Write information obtained via GetDiagRec / GetDiagField into log *)
	CONST proc = module + ".DiagLog";
	VAR res, len, recNumber : SHORTINT;
		nativeError : INTEGER;
		sqlState : ARRAY 8 OF CHAR;
		num : ARRAY 32 OF CHAR;
		msg : ARRAY 1024 OF CHAR;
	BEGIN
		IF (log # NIL) & (log.level > 0) THEN
			CASE retcode OF
				Ws.SQL_SUCCESS :	(* Do nothing, everything went fine *)
			|	Ws.SQL_INVALID_HANDLE :  log.Error(proc,"invalid handle");
			|	Ws.SQL_NO_DATA : log.Error(proc,"no data");
			ELSE
				recNumber := 1;
				REPEAT
					res := Ws.SQLGetDiagRecW(handleType,handle,recNumber,sqlState,nativeError,msg,LEN(msg),len);
					CASE res OF
						Ws.SQL_SUCCESS :
						Strings.IntToStr(nativeError,num);
						IF retcode = Ws.SQL_ERROR THEN
							log.Error(proc,"SqlState: " + sqlState + " Msg: " + msg + " NativeError: " + num)
						ELSE
							log.Info(proc,"SqlState: " + sqlState + " Msg: " + msg + " NativeError: " + num)
						END;
					|	Ws.SQL_SUCCESS_WITH_INFO :
						log.Error(proc,"Message Buffer to small, must be " + num);
					|	Ws.SQL_NO_DATA :
						(* No more diagnostic records *)
					ELSE
						HALT(102);
					END;
					INC(recNumber);
				UNTIL (res # Ws.SQL_SUCCESS);
				IF (retcode # Ws.SQL_SUCCESS_WITH_INFO) & (retcode # Ws.SQL_ERROR) THEN
					Strings.IntToStr(retcode,num); log.Error(proc,"retcode: " + num);
					HALT(101);
				END;
			END
		END
	END DiagLog;

PROCEDURE (f : Factory) Diag (retcode : SHORTINT),NEW;
	BEGIN
		DiagLog(f.log,retcode,Ws.SQL_HANDLE_ENV,f.env)
	END Diag;

PROCEDURE^ (c : Connection) Dead () : BOOLEAN,NEW;

PROCEDURE^ (f : Factory) Reconnect (con : Connection),NEW;

PROCEDURE (c : Connection) Diag (retcode : SHORTINT),NEW;
	BEGIN
		DiagLog(c.log,retcode,Ws.SQL_HANDLE_DBC,c.dbc);
		IF c.reconnect & c.Dead() THEN c.factory.Reconnect(c) END;
	END Diag;

PROCEDURE (rs : ResultSet) Diag (retcode : SHORTINT),NEW;
	VAR res : SHORTINT;
	BEGIN
		DiagLog(rs.con.log,retcode,Ws.SQL_HANDLE_STMT,rs.stmt);
		IF rs.con.reconnect & rs.con.Dead() THEN
			IF rs.stmt # Ws.SQL_NULL_HANDLE THEN
				res := Ws.SQLFreeHandle(Ws.SQL_HANDLE_STMT, rs.stmt);
				rs.stmt := Ws.SQL_NULL_HANDLE;
			END;
			rs.con.factory.Reconnect(rs.con)
		END;
	END Diag;



PROCEDURE (rs : ResultSet) Clear;
	VAR res : SHORTINT;
	BEGIN
		IF (rs.stmt # Ws.SQL_NULL_HANDLE) & (rs.con # NIL) & (rs.con.dbc # Ws.SQL_NULL_HANDLE) THEN
			(* Multiple Calls to SQLFreeHandle can lead to a NIL dereference, also when dbc is closed *)
			res := Ws.SQLFreeHandle(Ws.SQL_HANDLE_STMT, rs.stmt);
			IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
			rs.stmt := Ws.SQL_NULL_HANDLE
	 	END
	END Clear;

PROCEDURE (rs : ResultSet) Columns () : HSqlDb.Columns;
	VAR	i : INTEGER; colsize : LONGINT; res, nlen, typ, decdigits, nullable : SHORTINT;
		name : ARRAY 8192 OF CHAR;		(* Name can be quite long, e.g. a complete subquery *)
	BEGIN
		ASSERT(rs.cols > 0,20);
		IF rs.columns = NIL THEN
			NEW(rs.columns,rs.cols);
			FOR i := 0 TO rs.cols - 1 DO
				res := Ws.SQLDescribeColW(rs.stmt, SHORT(i + 1), name, LEN(name), nlen, typ, colsize, decdigits, nullable);
				IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
				rs.columns[i].name := Types.SpNew(name$);
				rs.columns[i].typ := ColOdbc2Cp(typ);
				rs.columns[i].maxlen := SHORT(MIN(colsize,MAX(INTEGER)));
			END;
		END;
		ASSERT(rs.cols = LEN(rs.columns),60);
		RETURN rs.columns
	END Columns;

PROCEDURE (rs : ResultSet) Connection () : Connection;
	BEGIN
		RETURN rs.con
	END Connection;

PROCEDURE (rs : ResultSet) FINALIZE;
	VAR i : INTEGER; res : SHORTINT; s : ARRAY 8192 OF CHAR;
	BEGIN
		IF (rs.stmt # Ws.SQL_NULL_HANDLE) & (rs.con # NIL) & (rs.con.dbc # Ws.SQL_NULL_HANDLE) THEN
			(* Multiple Calls to SQLFreeHandle can lead to a NIL dereference, also when dbc is closed *)
			IF (rs.con.log # NIL) & (rs.con.log.level >= Log.debug) THEN
				(* Windows 2003 + SQL-Server 2005 often fail here (hang / endless loop) if Ws.SQLDescribeColW is called *)
				s := "";
				IF rs.columns # NIL THEN
					s := ", Columns:";
					FOR i := 0 TO LEN(rs.columns) - 1 DO s := s + " " + rs.columns[i].name END;
				END;
				rs.con.log.Info(module + ".ResultSet.FINALIZE","Handle still valid" + s);
			END;
			res := Ws.SQLFreeHandle(Ws.SQL_HANDLE_STMT, rs.stmt);
			IF res # Ws.SQL_SUCCESS THEN DiagLog(rs.con.log,res,Ws.SQL_HANDLE_STMT,rs.stmt) END;
			rs.stmt := Ws.SQL_NULL_HANDLE
		END
	END FINALIZE;

PROCEDURE (rs : ResultSet) Fetch (row : INTEGER) : BOOLEAN,NEW;
	VAR res : SHORTINT;
	BEGIN
		IF (rs.cursorType IN {HSqlDb.ctStatic,HSqlDb.ctDynamic}) & (Ws.SQL_CA1_ABSOLUTE IN rs.con.ca1[rs.cursorType]) THEN
			(* MySQL 5.0 MyODBC 3.51.21 return wrong cursor-attributes, so we explicitly check the cursorType *)
			IF row = 0 THEN res := Ws.SQLFetchScroll(rs.stmt, Ws.SQL_FETCH_FIRST, 0)
			ELSE res := Ws.SQLFetchScroll(rs.stmt, Ws.SQL_FETCH_ABSOLUTE, row + 1)
			END;
			CASE res OF
				Ws.SQL_SUCCESS : rs.row := row; rs.end := FALSE
			|	Ws.SQL_NO_DATA : rs.end := TRUE
			ELSE rs.Diag(res); RETURN FALSE
			END;
		ELSIF (Ws.SQL_CA1_NEXT IN rs.con.ca1[rs.cursorType]) & (rs.row < row) THEN
			res := Ws.SQL_SUCCESS;
			WHILE (rs.row < row) & (res = Ws.SQL_SUCCESS) DO
				res := Ws.SQLFetchScroll(rs.stmt, Ws.SQL_FETCH_NEXT, 0);
				CASE res OF
					Ws.SQL_SUCCESS : INC(rs.row); rs.end := FALSE
				|	Ws.SQL_NO_DATA : rs.end := TRUE
				ELSE rs.Diag(res); RETURN FALSE
				END;
			END;
		ELSE HALT(100)
		END;
		RETURN TRUE
	END Fetch;

PROCEDURE (rs : ResultSet) GetData (VAR arr : Types.StrArr; OUT blob : HSqlDb.Blob),NEW;
	VAR res, resD, lenD : SHORTINT; i, count : INTEGER; len : LONGINT; columns : HSqlDb.Columns;
		buf : ARRAY 65536 OF CHAR; sbuf : ARRAY 65536 OF SHORTCHAR; bbuf : ARRAY 65536 OF BYTE;
		sqlState : ARRAY 8 OF CHAR; nativeError : INTEGER; msg : ARRAY 1024 OF CHAR;
		bb : HSqlDb.Blob; wr : Files.Writer;
	BEGIN
		IF (arr = NIL) OR (LEN(arr) < rs.cols) THEN NEW(arr,rs.cols) END;
		Types.SaClear(arr); blob := NIL;
		IF ~rs.end THEN
			IF rs.columns = NIL THEN columns := rs.Columns() END;		(* just provoke setting of rs.columns *)
			FOR i := 0 TO rs.cols - 1 DO
				count := 0;
				IF (rs.columns[i].typ = HSqlDb.typBlob) THEN NEW(bb); bb.file := Files.factory.Temp(); wr := bb.file.WrNew() END;
				REPEAT
                    len := 0;
					IF (rs.columns[i].typ = HSqlDb.typBlob) THEN
						res := Ws.SQLGetData(rs.stmt, SHORT(i + 1), Ws.SQL_C_BINARY, SYSTEM.ADR(bbuf), LEN(bbuf), len);
						IF ((res = Ws.SQL_SUCCESS) OR (res = Ws.SQL_SUCCESS_WITH_INFO)) & ((len > 0) OR (len = Ws.SQL_NO_TOTAL)) THEN
							IF (len = Ws.SQL_NO_TOTAL) OR (len > LEN(bbuf)) THEN len := LEN(bbuf) END;
							wr.Block(bbuf,0,SHORT(len))
						END
					ELSE
						IF ~unix THEN
							(** not supported by unixODBC 2.2.12 *)
							res := Ws.SQLGetData(rs.stmt, SHORT(i + 1), Ws.SQL_C_WCHAR, SYSTEM.ADR(buf), SIZE(CHAR)*LEN(buf), len);
						ELSE
							res := Ws.SQLGetData(rs.stmt, SHORT(i + 1), Ws.SQL_C_CHAR, SYSTEM.ADR(sbuf), LEN(sbuf), len);
							buf := sbuf$;
						END;
						IF ((res = Ws.SQL_SUCCESS) OR (res = Ws.SQL_SUCCESS_WITH_INFO)) & ((len > 0) OR (len = Ws.SQL_NO_TOTAL)) THEN Types.SpAppend(arr[i],buf) END;
					END;
					IF res = Ws.SQL_SUCCESS_WITH_INFO THEN
						resD := Ws.SQLGetDiagRecW(Ws.SQL_HANDLE_STMT,rs.stmt,1,sqlState,nativeError,msg,LEN(msg),lenD);
						(* SQL-State 01004 = truncated, multiple calls to SQLGetData will return the data *)
						IF sqlState # "01004" THEN
							(* not truncated Data *)
							rs.Diag(res);
							res := Ws.SQL_SUCCESS;	(* exit the Repeat-Loop *)
						END;
					END;
					INC(count);	(* just for curiosity *)
				UNTIL res # Ws.SQL_SUCCESS_WITH_INFO;
				IF (rs.columns[i].typ = HSqlDb.typBlob) THEN
					IF blob = NIL THEN blob := bb ELSE blob.AddTail(bb) END;
				END;
				IF (res # Ws.SQL_SUCCESS) THEN rs.Diag(res) END;
				IF (Log.log.level >= Log.debug) & (count > 31) THEN
					Strings.IntToStr(count,msg);
					Log.Debug(module + ".ResultSet.GetData","count " + msg);
				END;
			END;
		END;
	END GetData;

PROCEDURE (rs : ResultSet) ReadB (row : INTEGER; VAR arr : Types.StrArr; OUT blob : HSqlDb.Blob);
	BEGIN
		IF rs.Fetch(row) THEN rs.GetData(arr,blob)
		ELSIF (arr # NIL) THEN Types.SaClear(arr); blob := NIL
		END
	END ReadB;

PROCEDURE (rs : ResultSet) ReadNextB (VAR arr : Types.StrArr; OUT blob : HSqlDb.Blob);
	BEGIN
		IF rs.Fetch(rs.row + 1) THEN rs.GetData(arr,blob)
		ELSIF arr # NIL THEN Types.SaClear(arr)
		END
	END ReadNextB;

PROCEDURE (rs : ResultSet) Rows () : INTEGER;
(* Try to determine the rows *)
	VAR res : SHORTINT; rows : LONGINT;
	BEGIN
		IF Ws.SQL_CA1_ABSOLUTE IN rs.con.ca1[rs.cursorType] THEN
			res := Ws.SQLFetchScroll(rs.stmt, Ws.SQL_FETCH_LAST, 0);
			IF res = Ws.SQL_SUCCESS THEN
				(* Now lets get the actual row number *)
				res := Ws.SQLGetStmtAttr(rs.stmt, Ws.SQL_ROW_NUMBER, SYSTEM.ADR(rows), Ws.SQL_IS_INTEGER, NIL);
				IF res # Ws.SQL_SUCCESS THEN rs.Diag(res)
				ELSE
					IF (rows <= 1) THEN
						(* ODBC-Documentation: "If the number of the current row cannot be determined or there is no current row, the driver returns 0." *)
						(* We also double-check for row = 1 *)
						rows := 0;
						res := Ws.SQLFetchScroll(rs.stmt, Ws.SQL_FETCH_FIRST, 0);
						WHILE res = Ws.SQL_SUCCESS DO
							INC(rows);
							res := Ws.SQLFetchScroll(rs.stmt, Ws.SQL_FETCH_NEXT, 0);
						END;
					END;
					RETURN SHORT(MIN(rows,MAX(INTEGER)))
				END
			ELSIF res # Ws.SQL_NO_DATA THEN rs.Diag(res)
			END
		ELSE
			IF rs.con.log # NIL THEN rs.con.log.Error(module + ".ResultSet.Rows","Cursor useless") END
		END;
		RETURN 0
	END Rows;



PROCEDURE (c : Connection) Close*;
(* Deallocate Connection Handle *)
	VAR res : SHORTINT;
	BEGIN
		IF c.dbc # Ws.SQL_NULL_HANDLE THEN
			c.reconnect := FALSE;	(* Disable reconnection here *)
			c.Rollback;			(* cancel running transactions *)
			res := Ws.SQLDisconnect(c.dbc);
			IF res # Ws.SQL_SUCCESS THEN c.Diag(res) END;
			res := Ws.SQLFreeHandle(Ws.SQL_HANDLE_DBC, c.dbc);
			IF res # Ws.SQL_SUCCESS THEN c.Diag(res) END;
			c.dbc := Ws.SQL_NULL_HANDLE
		END;
	END Close;

PROCEDURE (c : Connection) Commit*;
	VAR res : SHORTINT;
	BEGIN
		Log.Debug(module + ".Connection.Commit","");
		res := Ws.SQLEndTran(Ws.SQL_HANDLE_DBC, c.dbc, Ws.SQL_COMMIT);
		IF res # Ws.SQL_SUCCESS THEN c.Diag(res) END;
	END Commit;

PROCEDURE (c : Connection) Dbms* () : INTEGER;
	VAR res, len : SHORTINT; dbms, version : ARRAY 256 OF CHAR;
	BEGIN
		IF c.dbms = -1 THEN
			dbms := ''; version := '';
			res := Ws.SQLGetInfoW(c.dbc,Ws.SQL_DBMS_NAME,SYSTEM.ADR(dbms),255,len);
			IF res # Ws.SQL_SUCCESS THEN c.Diag(res) END;
			res := Ws.SQLGetInfoW(c.dbc,Ws.SQL_DBMS_VER,SYSTEM.ADR(version),255,len);
			IF res # Ws.SQL_SUCCESS THEN c.Diag(res) END;
			Log.Debug(module + ".Connection.Dbms",dbms + " " + version);
			IF dbms = "MySQL" THEN c.dbms := HSqlDb.dbMySql
			ELSIF dbms = "Microsoft SQL Server" THEN c.dbms := HSqlDb.dbMsSql
			ELSE c.dbms := 0
			END
		END;
		RETURN c.dbms
	END Dbms;

PROCEDURE (c : Connection) Dead () : BOOLEAN,NEW;
	VAR res : SHORTINT; val : INTEGER;
	BEGIN
		res := Ws.SQLGetConnectAttr(c.dbc, Ws.SQL_ATTR_CONNECTION_DEAD, SYSTEM.ADR(val), Ws.SQL_IS_INTEGER, NIL);
		IF res = Ws.SQL_SUCCESS THEN RETURN val = Ws.SQL_CD_TRUE
		ELSE
			(* no call to c.Diag to prevent endless loop *)
			DiagLog(c.log,res,Ws.SQL_HANDLE_DBC,c.dbc); RETURN TRUE
		END;
	END Dead;

PROCEDURE (c : Connection) ExecB* (cursorType : INTEGER; IN statement : ARRAY OF CHAR; blob : HSqlDb.Blob) : ResultSet;
	CONST proc = module + ".Connection.ExecBlob";
	VAR rs : ResultSet; res, cols, p : SHORTINT; ct, len : INTEGER; blobAnchor : HSqlDb.Blob;
		bbuf : POINTER TO ARRAY OF BYTE; rd : Files.Reader;
        count: INTEGER;
	BEGIN
		ASSERT(cursorType IN {HSqlDb.ctForwardOnly .. HSqlDb.ctDynamic},20);
		IF statement # "" THEN
			Log.Debug(proc + " statement",statement);
			NEW(rs); rs.cursorType := cursorType; rs.con := c;
			res := Ws.SQLAllocHandle(Ws.SQL_HANDLE_STMT,c.dbc,rs.stmt);
			IF res # Ws.SQL_SUCCESS THEN c.Diag(res)
			ELSE
				IF (cursorType = HSqlDb.ctForwardOnly) & (c.dbms = HSqlDb.dbMsSql) THEN
					(* MS-SQL Server / ODBC does not like forward-only cursors
						Using them provokes one of the following errors
							HY000 [Microsoft][ODBC SQL Server Driver]Connection is busy with results for another hstmt
							24000 [Microsoft][ODBC SQL Server Driver]Invalid cursor state
						so we switch to save mode here
						other optional solution would be one connection per Stmt-Handle
					*)
					cursorType := HSqlDb.ctStatic
				END;
				(* Set Cursor-Type *)
				CASE cursorType OF
					HSqlDb.ctForwardOnly : ct := Ws.SQL_CURSOR_FORWARD_ONLY
				|	HSqlDb.ctStatic : ct := Ws.SQL_CURSOR_STATIC
				|	HSqlDb.ctDynamic : ct := Ws.SQL_CURSOR_DYNAMIC
				END;
 				res := Ws.SQLSetStmtAttr(rs.stmt, Ws.SQL_CURSOR_TYPE, ct, 0);
				IF res # Ws.SQL_SUCCESS THEN rs.Diag(res)
				ELSE
					res := Ws.SQLPrepareW(rs.stmt, statement, Ws.SQL_NTS);
					IF res # Ws.SQL_SUCCESS THEN rs.Diag(res);
						Log.Warn(proc + " Prepare","failed: " + statement);
					ELSE
						blobAnchor := blob; p := 1; count := 0;
                        WHILE blob # NIL DO INC(count); blob := blob.Next() END;
                        blob := blobAnchor; NEW(rs.buffers,count+1); NEW(rs.lengths,count+1);
						WHILE (blob # NIL) & (res = Ws.SQL_SUCCESS) DO
							IF blob.file = NIL THEN len := 0 ELSE len := blob.file.Len() END;
							IF len = 0 THEN NEW(bbuf,1)
							ELSE NEW(bbuf,len); rd := blob.file.RdNew(); rd.Block(bbuf,0,LEN(bbuf),len);
							END;
							rs.buffers[p] := bbuf; rs.lengths[p] := len;
                            res := Ws.SQLBindParameter(rs.stmt,p,Ws.SQL_PARAM_INPUT,Ws.SQL_C_BINARY,Ws.SQL_LONGVARBINARY,
											len,0,SYSTEM.ADR(rs.buffers[p]^),len,rs.lengths[p]);
							IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
							INC(p); blob := blob.Next();
						END;
						IF res = Ws.SQL_SUCCESS THEN
							res := Ws.SQLExecute(rs.stmt);
							IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
							IF (res = Ws.SQL_SUCCESS) OR (res = Ws.SQL_SUCCESS_WITH_INFO) THEN
								(* get # of columns *)
								res := Ws.SQLNumResultCols(rs.stmt,cols);
								IF res # Ws.SQL_SUCCESS THEN rs.Diag(res)
								ELSE
									rs.cols := cols;
									(* Current row is undefined / before beginning *)
									rs.row := -1;
									RETURN rs
								END
							END
						END
					END
				END
			END
		END;
		IF rs # NIL THEN rs.Clear END;
		RETURN NIL
	END ExecB;

PROCEDURE (c : Connection) FINALIZE-;
	BEGIN
		c.Close
	END FINALIZE;

PROCEDURE (c : Connection) LastAutoVal* () : LONGINT;
	VAR rs : HSqlDb.ResultSet; arr : Types.StrArr; stmt : ARRAY 256 OF CHAR;
	BEGIN
		CASE c.dbms OF
			HSqlDb.dbMySql : stmt := "select last_insert_id()"
		|	HSqlDb.dbMsSql : stmt := "select @@identity"		(** scope_identity() is better, but does not work with SQL-Server 2000 *)
		ELSE stmt := ""; c.log.Error(module + ".Connection.LastAutoVal","unknown DBMS")
		END;
		IF stmt # "" THEN
			rs := c.Exec(HSqlDb.ctForwardOnly,stmt);
			IF rs # NIL THEN
				rs.ReadNext(arr); rs.Clear;
				IF (arr # NIL) & (arr[0] # NIL) & (arr[0]$ # "") THEN RETURN Strings.IntL(arr[0]$) END;
			END;
		END;
		RETURN 0
	END LastAutoVal;

PROCEDURE (c : Connection) Rollback*;
	VAR res : SHORTINT;
	BEGIN
		Log.Debug(module + ".Connection.Rollback","");
		res := Ws.SQLEndTran(Ws.SQL_HANDLE_DBC, c.dbc, Ws.SQL_ROLLBACK);
		IF res # Ws.SQL_SUCCESS THEN c.Diag(res) END;
	END Rollback;

PROCEDURE (c : Connection) TableColumns* (IN tableName : ARRAY OF CHAR) : HSqlDb.Columns;
	VAR rs : ResultSet; res, cols : SHORTINT; i, len : INTEGER; arr : Types.StrArr; columns : HSqlDb.Columns;
		sTableName : ARRAY 256 OF SHORTCHAR;
	BEGIN
		columns := NIL;
		NEW(rs); rs.con := c; rs.cursorType := HSqlDb.ctStatic;
		res := Ws.SQLAllocHandle(Ws.SQL_HANDLE_STMT, c.dbc, rs.stmt);
		IF res # Ws.SQL_SUCCESS THEN c.Diag(res) END;
		res := Ws.SQLSetStmtAttr(rs.stmt,Ws.SQL_CURSOR_TYPE,Ws.SQL_CURSOR_STATIC,0);
		IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
		sTableName := SHORT(tableName);
		res := Ws.SQLColumns(rs.stmt, NIL, 0, NIL, 0, sTableName, Ws.SQL_NTS, NIL, 0);
		IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
		res := Ws.SQLNumResultCols(rs.stmt,cols);
		IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
		rs.cols := cols;
		rs.row := -1;	(* Current row is undefined / before beginning *)
		len := rs.Rows();
		IF len > 0 THEN
			NEW(columns,len); i := 0;
			LOOP
				rs.ReadNext(arr);
				IF rs.end THEN EXIT END;
				columns[i].name := Types.SpNew(arr[3]$);
				columns[i].typ := ColOdbc2Cp(Strings.Int(arr[4]$));
				IF (columns[i].typ = HSqlDb.typUnknown) & (c.log # NIL) THEN
					c.log.Error(module + ".Connection.TableColumns","Typ unknown " + arr[4])
				END;
				columns[i].maxlen := Strings.Int(arr[6]);
				columns[i].pk := FALSE;
				columns[i].auto := FALSE;
				INC(i);
			END;
			ASSERT(i = len,100);
		END;
		IF columns # NIL THEN
			(* We want to reuse the stmt so we just call FreeStmt instead of FreeHandle *)
			res := Ws.SQLFreeStmt(rs.stmt,Ws.SQL_CLOSE);
			IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
			res := Ws.SQLPrimaryKeys(rs.stmt, NIL, 0, NIL, 0, sTableName, Ws.SQL_NTS);
			IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
			res := Ws.SQLNumResultCols(rs.stmt,cols);
			IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
			rs.cols := cols;
			rs.row := -1;	(* Current row is undefined / before beginning *)
			LOOP
				rs.ReadNext(arr);
				IF rs.end THEN EXIT END;
				i := 0; WHILE (i < LEN(columns)) & (arr[3]$ # columns[i].name$) DO INC(i) END;
				IF i < LEN(columns) THEN columns[i].pk := TRUE END;
			END;
		END;
		rs.Clear;
		RETURN columns
	END TableColumns;

PROCEDURE (c : Connection) Tables* () : Types.StrArr;
	VAR rs : ResultSet; res, cols : SHORTINT; i, len : INTEGER; arr, tab : Types.StrArr;
	BEGIN
		NEW(rs); rs.con := c; rs.cursorType := HSqlDb.ctStatic;
		res := Ws.SQLAllocHandle(Ws.SQL_HANDLE_STMT, c.dbc, rs.stmt);
		IF res # Ws.SQL_SUCCESS THEN c.Diag(res) END;
		res := Ws.SQLSetStmtAttr(rs.stmt,Ws.SQL_CURSOR_TYPE,Ws.SQL_CURSOR_STATIC,0);
		IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
		res := Ws.SQLTables(rs.stmt, NIL, 0, NIL, 0, NIL, 0, NIL, 0);
		IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
		(* get columns *)
		res := Ws.SQLNumResultCols(rs.stmt,cols);
		IF res # Ws.SQL_SUCCESS THEN rs.Diag(res) END;
		rs.cols := cols;
		(* Current row is undefined / before beginning *)
		rs.row := -1;
		len := rs.Rows(); ASSERT(len > 0,103);
		NEW(tab,len); i := 0;
		LOOP
			rs.ReadNext(arr);
			IF rs.end THEN EXIT END;
			IF (arr[2] # NIL) & (arr[2]$ # "") & (arr[3]$ = "TABLE") THEN
				tab[i] := Types.SpNew(arr[2]); INC(i)
			END;
		END;
		rs.Clear;
		IF i < len THEN
			arr := tab; NEW(tab,i);
			FOR i := 0 TO LEN(tab) - 1 DO tab[i] := arr[i] END;
		END;
		RETURN tab
	END Tables;



PROCEDURE (f : Factory) Close,NEW;
(* Deallocate ODBC Environement *)
	VAR res : SHORTINT;
	BEGIN
		IF f.env # Ws.SQL_NULL_HANDLE THEN
			res := Ws.SQLFreeHandle(Ws.SQL_HANDLE_ENV, f.env);
			IF res # Ws.SQL_SUCCESS THEN f.Diag(res) END;
			f.env := Ws.SQL_NULL_HANDLE;
		END;
	END Close;

PROCEDURE (f : Factory) FINALIZE-;
	BEGIN
		f.Close
	END FINALIZE;

PROCEDURE (f : Factory) Connect (con : Connection) : BOOLEAN,NEW;
(* establish a connection  *)
	VAR res, len : SHORTINT; i : INTEGER;
		inConnstr, outConnstr : ARRAY 1024 OF CHAR;
	BEGIN
		ASSERT(con # NIL,20); ASSERT(con.dbc = Ws.SQL_NULL_HANDLE,21);
        IF LEN(con.connStr$) >= LEN(inConnstr) THEN RETURN FALSE END;
		res := Ws.SQLAllocHandle(Ws.SQL_HANDLE_DBC,f.env,con.dbc);
		IF res # Ws.SQL_SUCCESS THEN f.Diag(res) END;
		(* Set Connection attributes ... before doing the connect *)
		(* No popping up Dialog-Boxes, we log statements *)
		(* SQL_DRIVER_NOPROMPT is passed to SQLDriverConnect below. *)
		(* No Auto-Commit *)
		res := Ws.SQLSetConnectAttr(con.dbc, Ws.SQL_AUTOCOMMIT, Ws.SQL_AUTOCOMMIT_OFF, 0);
		IF res # Ws.SQL_SUCCESS THEN con.Diag(res) END;
		IF res = Ws.SQL_SUCCESS THEN
			(* Connect to the Driver *)
			inConnstr := con.connStr$;
			res := Ws.SQLDriverConnectW(con.dbc, 0, inConnstr, Ws.SQL_NTS, outConnstr, LEN(outConnstr), len, Ws.SQL_DRIVER_NOPROMPT);
			IF res # Ws.SQL_SUCCESS THEN con.Diag(res) END;
			(* There are lot of reasons why the DriverConnect can fail, unreachable server, wrong user / pw and so on *)
			IF res = Ws.SQL_SUCCESS_WITH_INFO THEN res := Ws.SQL_SUCCESS END;
		END;
		IF res # Ws.SQL_SUCCESS  THEN
			(* Deallocate connection *)
			res := Ws.SQLFreeHandle(Ws.SQL_HANDLE_DBC, con.dbc);
			IF res # Ws.SQL_SUCCESS THEN con.Diag(res) END;
			con.dbc := Ws.SQL_NULL_HANDLE;
		ELSE
			(* Get Connection-Info *)
			res := Ws.SQLGetInfo(con.dbc,Ws.SQL_FORWARD_ONLY_CURSOR_ATTRIBUTES1,SYSTEM.ADR(con.ca1[HSqlDb.ctForwardOnly]),4,len);
			IF res # Ws.SQL_SUCCESS THEN con.Diag(res) END;
			res := Ws.SQLGetInfo(con.dbc,Ws.SQL_FORWARD_ONLY_CURSOR_ATTRIBUTES2,SYSTEM.ADR(con.ca2[HSqlDb.ctForwardOnly]),4,len);
			IF res # Ws.SQL_SUCCESS THEN con.Diag(res) END;
			res := Ws.SQLGetInfo(con.dbc,Ws.SQL_STATIC_CURSOR_ATTRIBUTES1,SYSTEM.ADR(con.ca1[HSqlDb.ctStatic]),4,len);
			IF res # Ws.SQL_SUCCESS THEN con.Diag(res) END;
			res := Ws.SQLGetInfo(con.dbc,Ws.SQL_STATIC_CURSOR_ATTRIBUTES2,SYSTEM.ADR(con.ca2[HSqlDb.ctStatic]),4,len);
			IF res # Ws.SQL_SUCCESS THEN con.Diag(res) END;
			res := Ws.SQLGetInfo(con.dbc,Ws.SQL_DYNAMIC_CURSOR_ATTRIBUTES1,SYSTEM.ADR(con.ca1[HSqlDb.ctDynamic]),4,len);
			IF res # Ws.SQL_SUCCESS THEN con.Diag(res) END;
			res := Ws.SQLGetInfo(con.dbc,Ws.SQL_DYNAMIC_CURSOR_ATTRIBUTES2,SYSTEM.ADR(con.ca2[HSqlDb.ctDynamic]),4,len);
			IF res # Ws.SQL_SUCCESS THEN con.Diag(res) END;
			con.dbms := -1; i := con.Dbms();
			IF con.dbms = HSqlDb.dbMsSql THEN
				(* Preserve Cursors over Transaction-End, makes life easier *)
				res := Ws.SQLSetConnectAttr(con.dbc, Ws.SQL_PRESERVE_CURSORS, Ws.SQL_PC_ON, 0);
				IF res # Ws.SQL_SUCCESS THEN con.Diag(res) END;
			END;
			RETURN TRUE
		END;
		RETURN FALSE
	END Connect;

PROCEDURE (f : Factory) New* (IN connectionString : ARRAY OF CHAR) : Connection;
	VAR con : Connection; res : SHORTINT;
	BEGIN
		ASSERT(connectionString # "",20);
		(* Allocate ODBC Environment, if not already done *)
		IF (f.numCon = 0) & (f.env = Ws.SQL_NULL_HANDLE) THEN
			res := Ws.SQLAllocHandle(Ws.SQL_HANDLE_ENV,Ws.SQL_NULL_HANDLE,f.env);
			IF res # Ws.SQL_SUCCESS THEN f.Diag(res)
			ELSE
				(* Initialize ODBC environment, set to version 3 *)
				res := Ws.SQLSetEnvAttr(f.env,Ws.SQL_ATTR_ODBC_VERSION,Ws.SQL_OV_ODBC3,0);
				IF res # Ws.SQL_SUCCESS THEN f.Diag(res) END;
			END;
		ELSE
			res := Ws.SQL_SUCCESS
		END;
		IF res = Ws.SQL_SUCCESS THEN
			(* Allocate new connection *)
			NEW(con);
			con.log := f.log;
			NEW(con.connStr,LEN(connectionString$) + 1);
			con.connStr^ := connectionString$;
			con.factory := f;
			con.dbc := Ws.SQL_NULL_HANDLE;
			con.reconnect := FALSE;
			IF f.Connect(con) THEN
				(* Connection established and attributes possibly set *)
				INC(f.numCon); RETURN con
			END
		END;
		IF f.numCon = 0 THEN f.Close END;
		RETURN NIL
	END New;

PROCEDURE (f : Factory) NewDsn* (IN dsn, uid, pwd, uidDbms, pwdDbms : ARRAY OF CHAR) : Connection,NEW;
(* Create a new connection from Data-Source-Name *)
	VAR s : ARRAY 1024 OF CHAR;

	PROCEDURE Add(IN key, val : ARRAY OF CHAR);
		BEGIN
			IF (key # "") & (val # "") THEN
				IF s[0] # 0X THEN s := s + " " + key + "=" + val + ";"
				ELSE s := key + "=" + val + ";"
				END
			END;
		END Add;

	BEGIN
		s := "";
		Add("DSN",dsn);
		Add("UID",uid);
		Add("PWD",pwd);
		Add("UIDDBMS",uidDbms);
		Add("PWDDBMS",pwdDbms);
		RETURN f.New(s)
	END NewDsn;

PROCEDURE (f : Factory) Reconnect (con : Connection),NEW;
	VAR res : SHORTINT; ok : BOOLEAN;
	BEGIN
		ASSERT(con # NIL,20);
		IF con.reconnect THEN
			con.reconnect := FALSE;		(* prevent nested calls / endless loop *)
			IF con.dbc # Ws.SQL_NULL_HANDLE THEN
				(* no call to con.Diag here, prevent endless loop, would not make much sense anyway *)
				res := Ws.SQLEndTran(Ws.SQL_HANDLE_DBC, con.dbc, Ws.SQL_ROLLBACK);
				res := Ws.SQLDisconnect(con.dbc);
				res := Ws.SQLFreeHandle(Ws.SQL_HANDLE_DBC, con.dbc);
				con.dbc := Ws.SQL_NULL_HANDLE;
			END;
			ok := f.Connect(con);
			IF con.log # NIL THEN
				IF ok THEN con.log.Info(module + ".Factory.Reconnect","ok")
				ELSE con.log.Info(module + ".Factory.Reconnect","failed")
				END
			END;
			con.reconnect := TRUE;
		END;
	END Reconnect;



PROCEDURE New* () : Factory;
	VAR f : Factory;
	BEGIN
		(* Some general preconditions *)
		NEW(f);
		(* Normally NEW sets all fields to NULL, but we are paranoid *)
		f.env := Ws.SQL_NULL_HANDLE;
		f.numCon := 0;
		f.log := Log.log;
		(* Could do some checks, wether ODBC is really available or anything else like that *)
		RETURN f;
	END New;

PROCEDURE Install*;
BEGIN IF HSqlDb.Get("ODBC") = NIL THEN HSqlDb.Add(New(),"ODBC") END END Install;

BEGIN
	unix := FALSE; (* Modern unixODBC supports SQL_C_WCHAR. *)
END O3bbHostSqlDbOdbc.
