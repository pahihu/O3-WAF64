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

MODULE O3bbOdbc ["libodbc.2.dylib"];
(* macOS unixODBC LP64 (not iODBC): SQLHANDLE and SQLLEN/SQLULEN are 64 bits; SQLINTEGER is 32 bits.
   SQLWCHAR is 16 bits in the standard unixODBC build. *)
IMPORT SYSTEM;
CONST
SQL_INVALID_HANDLE* = -2;
SQL_ERROR* = -1;
SQL_SUCCESS* = 0;
SQL_SUCCESS_WITH_INFO* = 1;
SQL_NO_DATA* = 100;
SQL_CHAR* = 1;
SQL_WCHAR* = -8;
SQL_NUMERIC* = 2;
SQL_DECIMAL* = 3;
SQL_INTEGER* = 4;
SQL_SMALLINT* = 5;
SQL_FLOAT* = 6;
SQL_REAL* = 7;
SQL_DOUBLE* = 8;
SQL_VARCHAR* = 12;
SQL_WVARCHAR* = -9;
SQL_C_CHAR* = 1;
SQL_C_WCHAR* = -8;
SQL_NTS* = -3;
SQL_CLOSE* = 0;
SQL_COMMIT* = 0;
SQL_ROLLBACK* = 1;
SQL_CD_TRUE* = 1;
SQL_ATTR_CONNECTION_DEAD* = 1209;
SQL_DATE* = 9;
SQL_TIME* = 10;
SQL_TIMESTAMP* = 11;
SQL_LONGVARCHAR* = -1;
SQL_WLONGVARCHAR* = -10;
SQL_BINARY* = -2;
SQL_VARBINARY* = -3;
SQL_LONGVARBINARY* = -4;
SQL_BIGINT* = -5;
SQL_TINYINT* = -6;
SQL_BIT* = -7;
SQL_TYPE_DATE* = 91;
SQL_TYPE_TIME* = 92;
SQL_TYPE_TIMESTAMP* = 93;
SQL_C_BINARY* = -2;
SQL_DRIVER_NOPROMPT* = 0;
SQL_NO_TOTAL* = -4;
SQL_DBMS_NAME* = 17;
SQL_DBMS_VER* = 18;
SQL_CURSOR_TYPE* = 6;
SQL_ROW_NUMBER* = 14;
SQL_CURSOR_FORWARD_ONLY* = 0;
SQL_CURSOR_DYNAMIC* = 2;
SQL_CURSOR_STATIC* = 3;
SQL_AUTOCOMMIT* = 102;
SQL_QUIET_MODE* = 111;
SQL_AUTOCOMMIT_OFF* = 0;
SQL_FETCH_NEXT* = 1;
SQL_FETCH_FIRST* = 2;
SQL_FETCH_LAST* = 3;
SQL_FETCH_ABSOLUTE* = 5;
SQL_PARAM_INPUT* = 1;
SQL_HANDLE_ENV* = 1;
SQL_HANDLE_DBC* = 2;
SQL_HANDLE_STMT* = 3;
SQL_IS_INTEGER* = -6;
SQL_NULL_HANDLE* = 0;
SQL_ATTR_ODBC_VERSION* = 200;
SQL_OV_ODBC3* = 3;
SQL_PRESERVE_CURSORS* = 1204;
SQL_PC_ON* = 1;
SQL_DYNAMIC_CURSOR_ATTRIBUTES1* = 144;
SQL_DYNAMIC_CURSOR_ATTRIBUTES2* = 145;
SQL_FORWARD_ONLY_CURSOR_ATTRIBUTES1* = 146;
SQL_FORWARD_ONLY_CURSOR_ATTRIBUTES2* = 147;
SQL_STATIC_CURSOR_ATTRIBUTES1* = 167;
SQL_STATIC_CURSOR_ATTRIBUTES2* = 168;
SQL_CA1_NEXT* = 0;
SQL_CA1_ABSOLUTE* = 1;
TYPE
    PTR* = SYSTEM.ADDRESS;
    HENV* = SYSTEM.ADDRESS;
    HDBC* = SYSTEM.ADDRESS;
    HSTMT* = SYSTEM.ADDRESS;
    HWND* = SYSTEM.ADDRESS;
    PSTR* = POINTER [untagged] TO ARRAY [untagged] OF SHORTCHAR;
    PWSTR* = POINTER [untagged] TO ARRAY [untagged] OF CHAR;
    RETCODE* = SHORTINT;
PROCEDURE [ccall] SQLAllocHandle* (hadletype: SHORTINT; henv: HENV; VAR [nil] phdbc: HDBC): RETCODE;
PROCEDURE [ccall] SQLDescribeColW* (hstmt: HSTMT; icol: SHORTINT; szColName: PWSTR; cbColNameMax: SHORTINT; VAR [nil] pcbColName: SHORTINT; VAR [nil] pfSqlType: SHORTINT; VAR [nil] pcbColDef: LONGINT; VAR [nil] pibScale: SHORTINT; VAR [nil] pfNullable: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLDisconnect* (hdbc: HDBC): RETCODE;
PROCEDURE [ccall] SQLGetDiagRecW* (handletype: SHORTINT; hstmt: HSTMT; recnumber: SHORTINT; szSqlState: PWSTR; VAR [nil] pfNativeError: INTEGER; szErrorMsg: PWSTR; cbErrorMsgMax: SHORTINT; VAR [nil] pcbErrorMsg: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLExecute* (hstmt: HSTMT): RETCODE;
PROCEDURE [ccall] SQLFreeStmt* (hstmt: HSTMT; fOption: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLFreeHandle* (handletype: SHORTINT; henv: HENV): RETCODE;
PROCEDURE [ccall] SQLNumResultCols* (hstmt: HSTMT; VAR [nil] pccol: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLPrepareW* (hstmt: HSTMT; szSqlStr: PWSTR; cbSqlStr: INTEGER): RETCODE;
PROCEDURE [ccall] SQLEndTran* (hadletype: SHORTINT; hdbc: HDBC; fType: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLColumns* (hstmt: HSTMT; szTableQualifier: PSTR; cbTableQualifier: SHORTINT; szTableOwner: PSTR; cbTableOwner: SHORTINT; szTableName: PSTR; cbTableName: SHORTINT; szColumnName: PSTR; cbColumnName: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLDriverConnect* (hdbc: HDBC; hwnd: HWND; szConnStrIn: PSTR; cbConnStrIn: SHORTINT; szConnStrOut: PSTR; cbConnStrOutMax: SHORTINT; VAR [nil] pcbConnStrOut: SHORTINT; fDriverCompletion: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLDriverConnectW* (hdbc: HDBC; hwnd: HWND; szConnStrIn: PWSTR; cbConnStrIn: SHORTINT; szConnStrOut: PWSTR; cbConnStrOutMax: SHORTINT; VAR [nil] pcbConnStrOut: SHORTINT; fDriverCompletion: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLGetConnectAttr* (connectionHandle: HDBC; attribute : INTEGER; valuePtr : PTR; bufferLength : INTEGER; VAR [nil] stringLengthPtr : INTEGER) : RETCODE;
PROCEDURE [ccall] SQLGetData* (hstmt: HSTMT; icol: SHORTINT; fCType: SHORTINT; rgbValue: PTR; cbValueMax: LONGINT; VAR [nil] pcbValue: LONGINT): RETCODE;
PROCEDURE [ccall] SQLGetInfo* (hdbc: HDBC; fInfoType: SHORTINT; rgbInfoValue: PTR; cbInfoValueMax: SHORTINT; VAR [nil] pcbInfoValue: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLGetInfoW* (hdbc: HDBC; fInfoType: SHORTINT; rgbInfoValue: PTR; cbInfoValueMax: SHORTINT; VAR [nil] pcbInfoValue: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLSetConnectAttr* (hdbc: HDBC; fOption: INTEGER; vParam: SYSTEM.ADDRESS; stringlength: INTEGER): RETCODE;
PROCEDURE [ccall] SQLSetStmtAttr* (hstmt: HSTMT; fOption: INTEGER; vParam: SYSTEM.ADDRESS; stringlength: INTEGER): RETCODE;
PROCEDURE [ccall] SQLGetStmtAttr* (hstmt: HSTMT; attribute: INTEGER; valuepointer: PTR; bufferlength: INTEGER; 
											VAR [nil] stringlengthptr: INTEGER): RETCODE;
PROCEDURE [ccall] SQLSetEnvAttr* (environment: HENV; attribute: INTEGER; valuepointer: PTR; stringlength: INTEGER): RETCODE;
PROCEDURE [ccall] SQLTables* (hstmt: HSTMT; szTableQualifier: PSTR; cbTableQualifier: SHORTINT; szTableOwner: PSTR; cbTableOwner: SHORTINT; szTableName: PSTR; cbTableName: SHORTINT; szTableType: PSTR; cbTableType: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLFetchScroll* (hstmt: HSTMT; fetchOrientation: SHORTINT; fetchOffset: LONGINT): RETCODE;
PROCEDURE [ccall] SQLPrimaryKeys* (hstmt: HSTMT; szTableQualifier: PSTR; cbTableQualifier: SHORTINT; szTableOwner: PSTR; cbTableOwner: SHORTINT; szTableName: PSTR; cbTableName: SHORTINT): RETCODE;
PROCEDURE [ccall] SQLBindParameter* (hstmt: HSTMT; ipar: SHORTINT; fParamType: SHORTINT; fCType: SHORTINT; fSqlType: SHORTINT; cbColDef: LONGINT; ibScale: SHORTINT; rgbValue: PTR; cbValueMax: LONGINT; VAR [nil] pcbValue: LONGINT): RETCODE;
END O3bbOdbc.
