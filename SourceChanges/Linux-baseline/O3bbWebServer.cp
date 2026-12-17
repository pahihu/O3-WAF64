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

MODULE O3bbWebServer;		(* äöüßÄÖÜ *)
(** Wrapper for calling O3stdWebServer in a loop *)
(* History
2008-10-05	wb	ActionStart modified
2008-05-08	wb	adaptions
2008-05-02	wb	modifications
2008-03-20	wb	adaption to modified O3stdWebServer
2008-03-11	wb	name changes for simpler synchronize to O3bbWebDispatcher
2008-02-21	wb	added Profiling support
2007-07-25	wb	subsituted O3bbVersion by O3bbConfig
2007-06-16	wb	modified StartServer, now uses global variables
09.02.2006	wb	Server.haltOnError included
17.10.2005	wb	no changes
29.09.2005	wb	added default server + startup mechanism
28.09.2005	wb	added import of O3bbDebug for saving traps
24.08.2005	wb	Server.Do depends on wether we are at the Developer-Version or not
25.05.2005	wb	modified Server.Do for easy debugging
13.04.2005	wb	removed Testing-Procedures
01.04.2005	wb	added license-constant
13.08.2004	wb	modifications
23.07.2003	wb	started first version
*)
IMPORT
	Dialog,
	Kernel,
	Services,
	StdLog,
	Strings := O3baseStrings,
	HUtil := O3hostUtil,
	WebServer := O3stdWebServer,
	O3bbConfig;

CONST
	copyright* = Strings.copyright;
	license* = Strings.license;
	name = "WebServer";

TYPE
	Action* = POINTER TO LIMITED RECORD (Services.Action)
		s- : WebServer.Server;
		cycle* : INTEGER;			(* Cycle-Time in mSec *)
		haltOnError* : BOOLEAN;		(* stop if a trap / error occurs *)
	END;

VAR 	action- : Action;			(* You can run multiple Actions within one blackbox *)
			(* But due to the Single-Process structures this does not make much sense. *)
			(* We provide one Standard-Action without prohibiting additional ones. *)
	addr- : ARRAY 32 OF CHAR;	(* IP-Adress / Interface, 0.0.0.0 = all Interfaces *)
	port- : INTEGER;			(* IP-Port *)
	profile* : INTEGER;			(* if profile > 0 then Do Profiling; if execution (mSec) > profile then Display ProfileInfo (DevProfiler) *)

PROCEDURE (a : Action) Do-;
	VAR start, stop : LONGINT; res : INTEGER;
	BEGIN
		IF ~a.haltOnError THEN
			(* Production use, don't stop the server if a Trap occurs  *)
			Services.DoLater(a,Services.Ticks() + a.cycle)
		END;
		IF profile > 0 THEN
			Dialog.Call("DevProfiler.Start","",res);
			start := Kernel.Time();
		END;
		a.s.Cycle;
		IF profile > 0 THEN
			stop := Kernel.Time();
			Dialog.Call("DevProfiler.Stop","",res);
			IF stop - start > profile THEN
				StdLog.String("O3bbWebServer ");
				StdLog.Int(stop - start);
				StdLog.String(" msec");
				StdLog.Ln;
				Dialog.Call("DevProfiler.ShowProfile","",res);
			END;
		END;
		IF a.haltOnError THEN
			(* Development use, if a Trap occurs stops automatically *)
			Services.DoLater(a,Services.Ticks() + a.cycle)
		END;
	END Do;

PROCEDURE ActionNew* (IN ipAddr : ARRAY OF CHAR; ipPort : INTEGER) : Action;
	VAR a : Action;
	BEGIN
		NEW(a);
		a.s := WebServer.New(ipAddr,ipPort);
		IF a.s # NIL THEN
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
			Services.RemoveAction(action); action.s.Close; action := NIL;
			IF HUtil.out # NIL THEN HUtil.out.Str(name + " stopped"); HUtil.out.Ln END
		END
	END ActionStop;

PROCEDURE ActionStart* (IN ipAddr : ARRAY OF CHAR; ipPort, ipPortMax : INTEGER);
	BEGIN
		ActionStop;
		IF ipAddr # "" THEN addr := ipAddr$ ELSE addr := "0.0.0.0" END;
		IF ipPort > 0 THEN port := ipPort - 1 ELSE port := 79 END;
		REPEAT INC(port); action := ActionNew(addr,port) UNTIL (action # NIL) OR (port >= ipPortMax);
		IF (HUtil.out # NIL) THEN
			IF (action # NIL) THEN HUtil.out.Str(name + " started on " + addr + ":"); HUtil.out.Int(port)
			ELSE HUtil.out.Str("Error: " + name + " start failed")
			END;
			HUtil.out.Ln;
		END
	END ActionStart;

PROCEDURE InvokeWebBrowser*;
(* Invoke Default Web-Browser with Std-Server *)
	VAR num : ARRAY 32 OF CHAR;
	BEGIN
		IF action # NIL THEN
			Strings.IntToStr(port,num);
			IF (addr # "0.0.0.0") THEN Dialog.OpenExternal("http://" + addr + ":" + num)
			ELSE Dialog.OpenExternal("http://127.0.0.1:" + num)
			END
		ELSE
			IF HUtil.out # NIL THEN
				HUtil.out.Str("InvokeWebBrowser failed: WebServer not running"); HUtil.out.Ln;
			END
		END
	END InvokeWebBrowser;

PROCEDURE Guard* (VAR par : Dialog.Par);
	BEGIN
		par.disabled := action = NIL
	END Guard;

BEGIN
	(* Use native BlackBox AMD64 trap viewer. *)
	profile := 0;
CLOSE
	ActionStop
END O3bbWebServer.
