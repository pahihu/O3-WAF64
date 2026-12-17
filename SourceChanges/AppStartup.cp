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

MODULE AppStartup;		(* äöüßÄÖÜ *)	(** O³ Demo *)
(** Start WebServer / WebApp *)
(* History
2009-09-18	wb	adaption
2009-08-18	wb	Adaption to new Framework-Version
*)
IMPORT
	Log := O3baseLog,
	Objects := O3baseObjects,
	We3 := O3baseWebElements3,
	Ws := O3baseWebServlets,
	HReflect := O3hostReflect,
	SObjects := O3stdObjects,
	SWs := O3stdWebServlets,
	SWuser := O3stdWebUser,
	BWs := O3bbWebServer,
	BConfig := O3bbConfig,
	O3bbStartup,
	O3bbPosix,
	Services,		(* by importing we bind abstract Host-Interfaces to concrete implementations *)
		(* not necessary if Config.Setup contains a call to O3bbStartup.Start *)
	AppMovies;

CONST
	copyright* = Objects.copyright;
	license* = Objects.license;
	module = "AppStartup";

VAR
	(* Config-Parameter *)
	httpAddr* : ARRAY 32 OF CHAR;		(* IP-Adresse / Interface, the WebServer shall use, 0.0.0.0 = alle Interfaces *)
	openBrowser* : BOOLEAN;
	httpPort* : INTEGER;					(* Port, for the WebServer *)
	httpPortMax* : INTEGER;				(* try port-range? *)

PROCEDURE Start*;
	VAR om : Objects.ObjectManager; pm : Objects.PersistenceManager;
		head : We3.Head; tail : We3.Tail; include : We3.IncString;
		s : Ws.Servlet;
	BEGIN
		(* Object-Manager *)
		pm := SObjects.PmDirNew("App/Objects"); ASSERT(pm # NIL,100);
		om := Objects.OmNew(pm);
		(* WebServer *)
		BWs.ActionStart(httpAddr,httpPort,httpPortMax);		(* start WebServer *)
		IF BWs.action # NIL THEN
			(* Server *)
			BWs.action.s.log := TRUE;		(* Enable Server-Log *)
			(* Authorization *)
			BWs.action.s.auth := SWuser.AuthenticatorNew(om);
			BWs.action.s.auth.realm := "O³ Demo";
			(* Head + Tail *)
			NEW(head); head.Init;
			head.doc.head.titlePrefix.Set("O³ - ");
			(* Initialize Version-Information, added as a comment to every created HTML-Page, handy for debugging *)
			IF HReflect.factory # NIL THEN HReflect.factory.CompileDate(module,head.doc.head.comment.version) END;
			head.doc.head.link.css[8].href.Set('/docs/app.css'); head.doc.head.link.css[8].media.Set('all');
			NEW(include);
			include.string.Set('<div id ="nav">'
			+' <a href="/?session=<!--#session-->">Home</a>'
			+' <a href="/menu?session=<!--#session-->">Menu</a>'
			+ '<a href="/login?session=<!--#session-->">Login</a>'
			+ '</div>');
			head.nav := include;
			NEW(tail); tail.Init;
			(* Servlets *)
			s := SWs.DefaultNew(head,tail);
			WITH s : SWs.Default DO
				s.file.rootPath := "App/HtDocs";
				s.info.rootPath := "App/HtInclude";
				s.info.navSkip := FALSE;
				s.start.title := "WebAppFramework";
				s.start.infoPath := "Start.html";
				BWs.action.s.ServletRegister(s);
			END;
			BWs.action.s.ServletRegister(SWs.LoginNew());
			BWs.action.s.ServletRegister(SWs.LogoutNew());
			BWs.action.s.ServletRegister(SWs.SysNew(head,tail));
			BWs.action.s.ServletRegister(SWuser.ServletNew(head,tail,om));
			(* App-Servlets *)
			BWs.action.s.ServletRegister(AppMovies.ServletNew(head,tail,om));
			(* Create Admin-Role + User, after registering all Servlets, so all keys are known *)
			SWuser.AdminCreate(om,BWs.action.s.Servlets(),"Admin");
			(* Invoke the Web-Browser *)
			IF openBrowser THEN BWs.InvokeWebBrowser END;
		END;
	END Start;

PROCEDURE ServeFor* (seconds: INTEGER);
(* Headless console command. Zero means no time limit. *)
    VAR r: INTEGER; deadline: LONGINT;
    BEGIN
        ASSERT(seconds >= 0,20);
        openBrowser := FALSE; Start;
        deadline := Services.Ticks() + LONG(seconds) * 1000;
        WHILE (BWs.action # NIL) & ((seconds = 0) OR (Services.Ticks() < deadline)) DO
            Services.actionHook.Step;
            r := O3bbPosix.usleep(10000)
        END;
        BWs.ActionStop
    END ServeFor;

PROCEDURE Serve*;
BEGIN ServeFor(0) END Serve;

BEGIN
	httpAddr := "127.0.0.1";
	openBrowser := TRUE;
	httpPort := 8000;
	httpPortMax := 8010;
	Log.log.level := Log.warn;
	IF BConfig.developer THEN
		Log.log.level := Log.debug;
		Log.log.errorHalt := TRUE;
		Log.log.warnHalt := TRUE;
		Log.log.infoHalt := FALSE;
		Log.log.debugHalt := FALSE;
	END
END AppStartup.
