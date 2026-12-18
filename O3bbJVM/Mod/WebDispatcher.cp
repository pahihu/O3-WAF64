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

MODULE O3bbWebDispatcher;
(* The caller drives the dispatcher on the same thread as the WAF event loop. *)
IMPORT WebDispatcher := O3stdWebDispatcher;
CONST copyright* = WebDispatcher.copyright; license* = WebDispatcher.license;
TYPE Action* = POINTER TO RECORD
  d-: WebDispatcher.Dispatcher;
  cycle*: INTEGER;
  haltOnError*: BOOLEAN
END;
VAR action-: Action; addr-: ARRAY 256 OF CHAR; port-: INTEGER;

PROCEDURE ActionNew*(IN ipAddr: ARRAY OF CHAR; ipPort: INTEGER): Action;
  VAR a: Action;
BEGIN
  IF (ipPort <= 0) OR (ipPort > 65535) THEN RETURN NIL END;
  NEW(a);
  IF ipAddr = "" THEN a.d := WebDispatcher.New("127.0.0.1",ipPort)
  ELSE a.d := WebDispatcher.New(ipAddr,ipPort)
  END;
  IF a.d = NIL THEN RETURN NIL END;
  a.cycle := 50; a.haltOnError := TRUE;
  RETURN a
END ActionNew;

PROCEDURE (a: Action) Do*,NEW;
BEGIN
  IF a.d # NIL THEN a.d.Cycle END;
RESCUE (x)
  IF a.haltOnError THEN THROW(x) END
END Do;

PROCEDURE (a: Action) Close*,NEW;
BEGIN IF a.d # NIL THEN a.d.Close; a.d := NIL END END Close;

PROCEDURE ActionStop*;
BEGIN IF action # NIL THEN action.Close; action := NIL END END ActionStop;

PROCEDURE ActionStart*(IN ipAddr: ARRAY OF CHAR; ipPort: INTEGER; tryOtherPorts: BOOLEAN);
BEGIN
  ActionStop;
  IF ipAddr = "" THEN addr := "127.0.0.1" ELSE addr := ipAddr$ END;
  IF ipPort > 0 THEN port := ipPort ELSE port := 80 END;
  action := ActionNew(addr,port);
  IF (action = NIL) & tryOtherPorts THEN
    port := 80;
    WHILE (action = NIL) & (port <= 84) DO
      action := ActionNew(addr,port); IF action = NIL THEN INC(port) END
    END;
    IF action = NIL THEN
      port := 8080;
      WHILE (action = NIL) & (port <= 8089) DO
        action := ActionNew(addr,port); IF action = NIL THEN INC(port) END
      END
    END
  END
END ActionStart;

PROCEDURE Cycle*;
BEGIN IF action # NIL THEN action.Do END END Cycle;

END O3bbWebDispatcher.
