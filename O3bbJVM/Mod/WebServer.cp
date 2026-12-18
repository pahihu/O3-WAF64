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

MODULE O3bbWebServer;
(* Headless equivalent of the native scheduler adapter. The caller owns
   the cycle loop and explicitly stops the action at shutdown. *)
IMPORT O3baseMath, WebServer := O3stdWebServer, HUtil := O3hostUtil, O3bbHostUtil,
  Log := O3stdLog;
CONST copyright* = O3bbHostUtil.copyright; license* = O3bbHostUtil.license;
TYPE Action* = POINTER TO RECORD
  s-: WebServer.Server;
  cycle*: INTEGER;
  haltOnError*: BOOLEAN
END;
VAR action-: Action; addr-: ARRAY 256 OF CHAR; port-: INTEGER;

PROCEDURE ActionNew*(IN ipAddr: ARRAY OF CHAR; ipPort: INTEGER): Action;
  VAR a: Action;
BEGIN
  IF (ipPort <= 0) OR (ipPort > 65535) THEN RETURN NIL END;
  NEW(a); a.s := WebServer.New(ipAddr,ipPort);
  IF a.s = NIL THEN RETURN NIL END;
  a.s.random := O3bbHostUtil.RandomNew();
  a.cycle := 50; a.haltOnError := TRUE;
  RETURN a
END ActionNew;

PROCEDURE (a: Action) Do*,NEW;
BEGIN IF a.s # NIL THEN a.s.Cycle END END Do;

PROCEDURE (a: Action) Close*,NEW;
BEGIN IF a.s # NIL THEN a.s.Close; a.s := NIL END END Close;

PROCEDURE ActionStop*;
BEGIN
  IF action # NIL THEN action.Close; action := NIL END;
  Log.LogfileStop
END ActionStop;

PROCEDURE ActionStart*(IN ipAddr: ARRAY OF CHAR; ipPort,ipPortMax: INTEGER);
  VAR last: INTEGER;
BEGIN
  ActionStop;
  IF ipAddr = "" THEN addr := "127.0.0.1" ELSE addr := ipAddr$ END;
  port := ipPort;
  IF (port <= 0) OR (port > 65535) THEN RETURN END;
  last := MIN(65535,MAX(ipPortMax,ipPort));
  action := ActionNew(addr,port);
  WHILE (action = NIL) & (port < last) DO
    INC(port); action := ActionNew(addr,port)
  END
END ActionStart;

PROCEDURE Cycle*;
BEGIN IF action # NIL THEN action.Do END END Cycle;

END O3bbWebServer.
