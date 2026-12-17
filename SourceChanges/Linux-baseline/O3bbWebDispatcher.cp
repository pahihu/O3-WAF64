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

MODULE O3bbWebDispatcher;		(* äöüßÄÖÜ *)
(** Wrapper for calling O3stdWebDispatcher in a loop *)
(* History
2008-05-02	wb	modifications
2008-03-11	wb	adaption to modified O3stdWebDispatcher
2007-07-25	wb	subsituted O3bbVersion by O3bbConfig
19.10.2005	wb	aus O3bbWebServer kopiert
*)
IMPORT
	Kernel,
	Services,
	Strings := O3baseStrings,
	HUtil := O3hostUtil,
	WebDispatcher := O3stdWebDispatcher,
	O3bbConfig;

CONST
	copyright* = Strings.copyright;
	license* = Strings.license;
	name = "WebDispatcher";

TYPE
	Action* = POINTER TO LIMITED RECORD (Services.Action)
		d- : WebDispatcher.Dispatcher;
		cycle* : INTEGER;			(* Cycle-Time in mSec *)
		haltOnError* : BOOLEAN;		(* stop if a trap / error occurs *)
	END;

VAR 	action- : Action;			(* You can run multiple Actions within one blackbox *)
			(* But due to the Single-Process structures this does not make much sense. *)
			(* We provide one Standard-Action without prohibiting additional ones. *)
	addr- : ARRAY 32 OF CHAR;	(* IP-Adress / Interface, 0.0.0.0 = all Interfaces *)
	port- : INTEGER;			(* IP-Port *)

PROCEDURE (a : Action) Do-;
	BEGIN
		IF ~a.haltOnError THEN
			(* Production use, don't stop the server if a Trap occurs  *)
			Services.DoLater(a,Services.Ticks() + a.cycle)
		END;
		a.d.Cycle;
		IF a.haltOnError THEN
			(* Development use, if a Trap occurs stops automatically *)
			Services.DoLater(a,Services.Ticks() + a.cycle)
		END;
	END Do;

PROCEDURE ActionNew* (IN ipAddr : ARRAY OF CHAR; ipPort : INTEGER) : Action;
	VAR a : Action;
	BEGIN
		NEW(a);
		a.d := WebDispatcher.New(ipAddr,ipPort);
		IF a.d # NIL THEN
			a.cycle := 50;	(* default cycle-time 50 mSec *)
			Services.DoLater(a,Services.now);
			IF O3bbConfig.developer THEN a.haltOnError := TRUE ELSE a.haltOnError := FALSE END;
			RETURN a
		ELSE
			RETURN NIL
		END;
	END ActionNew;



PROCEDURE ActionStop*;
	BEGIN
		IF action # NIL THEN
			Services.RemoveAction(action);
			action.d.Close;
			action := NIL;
			IF HUtil.out # NIL THEN
				HUtil.out.Str(name + " stopped"); HUtil.out.Ln;
			END
		END
	END ActionStop;

PROCEDURE ActionStart* (IN ipAddr : ARRAY OF CHAR; ipPort : INTEGER; tryOtherPorts : BOOLEAN);
	BEGIN
		ActionStop;
		IF ipAddr # "" THEN addr := ipAddr$ ELSE addr := "0.0.0.0" END;
		IF ipPort > 0 THEN port := ipPort ELSE port := 80 END;
		action := ActionNew(addr,port);
		IF (action = NIL) & tryOtherPorts THEN
			(* try other ports *)
			IF port # 80 THEN port := 79 END;
			REPEAT INC(port); action := ActionNew(addr,port) UNTIL (action # NIL) OR (port > 84);
			IF action = NIL THEN
				port := 8079;
				REPEAT INC(port); action := ActionNew(addr,port) UNTIL (action # NIL) OR (port > 8089);
			END;
			(* try default ports on default interface *)
			IF action = NIL THEN
				addr := "0.0.0.0"; port := 79;
				REPEAT INC(port); action := ActionNew(addr,port) UNTIL (action # NIL) OR (port > 84);
			END;
			IF action = NIL THEN
				port := 8079;
				REPEAT INC(port); action := ActionNew(addr,port) UNTIL (action # NIL) OR (port > 8089);
			END;
		END;
		IF (HUtil.out # NIL) THEN
			IF (action # NIL) THEN HUtil.out.Str(name + " started on " + addr + ":"); HUtil.out.Int(port)
			ELSE HUtil.out.Str("Error: " + name + " start failed")
			END;
			HUtil.out.Ln;
		END
	END ActionStart;

BEGIN
	(* Use native BlackBox AMD64 trap viewer. *)
CLOSE
	ActionStop
END O3bbWebDispatcher.
