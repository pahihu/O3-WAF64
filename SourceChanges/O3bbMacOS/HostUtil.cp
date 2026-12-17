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

MODULE O3bbHostUtil;		(* äöüßÄÖÜ *)
(** BlackBox-Implementation of O3hostUtil *)
(* History
2009-07-12	wb	adaption
2007-11-17	wb	Clock.Ticks modified
2007-11-14	wb	adaption to modified O3hostUtil.Clock
31.08.2005	wb	added msec assignment to Clock.GetUTC, added Clock.Ticks()
01.04.2005	wb	added license-constant, modified object creation
11.08.2003	wb	added Logging
25.07.2003	wb	adapted to UTC
16.07.2003	wb	started first version
*)
IMPORT
	Kernel,
	SYSTEM, P := O3bbPosix, D := DarwinDateNative,
	Dates := O3baseDates,
	O3hostUtil,
	BBLog := Log, Console := DevCompilerLog;

CONST
	copyright* = O3hostUtil.copyright;
	license* = O3hostUtil.license;

TYPE
	Clock = POINTER TO RECORD (O3hostUtil.Clock) END;

	Log = POINTER TO RECORD (O3hostUtil.Log) END;

PROCEDURE Stamp(utc: BOOLEAN; OUT s: Dates.Stamp);
    VAR t: P.timespec; tm: D.tm; r: INTEGER;
    BEGIN
        r := P.clock_gettime(P.CLOCK_REALTIME,t); ASSERT(r = 0,100);
        IF utc THEN tm := D.gmtime(SYSTEM.ADR(t.tv_sec)) ELSE tm := D.localtime(SYSTEM.ADR(t.tv_sec)) END;
        ASSERT(tm # NIL,101);
        s.year := tm.tm_year + 1900; s.month := tm.tm_mon + 1; s.day := tm.tm_mday;
        s.hour := tm.tm_hour; s.minute := tm.tm_min; s.second := tm.tm_sec;
        s.msec := SHORT(t.tv_nsec DIV 1000000)
    END Stamp;
PROCEDURE (c: Clock) Local(OUT s: Dates.Stamp);
    BEGIN Stamp(FALSE,s) END Local;
PROCEDURE (c: Clock) Utc(OUT s: Dates.Stamp);
    BEGIN Stamp(TRUE,s) END Utc;
PROCEDURE (c : Clock) Ticks () : LONGINT;
	BEGIN
		(* Kernel uses WinApi.GetTickCount() and handles 32bit Wrap around after 49,7 days *)
		(* On Windows-Vista or Wine we could use WinApi.GetTickCount64 *)
		RETURN Kernel.Time()
	END Ticks;

PROCEDURE ClockNew* () : O3hostUtil.Clock;
	VAR c : Clock;
	BEGIN
		NEW(c); RETURN c
	END ClockNew;




PROCEDURE (l : Log) Char(ch : CHAR);
	BEGIN
		IF Kernel.ThisLoadedMod("StdLog")#NIL THEN BBLog.Char(ch) ELSE Console.Char(ch) END
	END Char;

PROCEDURE (l : Log) Ln;
	BEGIN
		IF Kernel.ThisLoadedMod("StdLog")#NIL THEN BBLog.Ln ELSE Console.Ln END
	END Ln;

PROCEDURE (l : Log) Str(IN s : ARRAY OF CHAR);
	BEGIN
		IF Kernel.ThisLoadedMod("StdLog")#NIL THEN BBLog.String(s) ELSE Console.String(s) END
	END Str;

PROCEDURE (l : Log) Tab;
	BEGIN
		IF Kernel.ThisLoadedMod("StdLog")#NIL THEN BBLog.Tab ELSE Console.Char(09X) END
	END Tab;

PROCEDURE LogNew* () : O3hostUtil.Log;
	VAR l : Log;
	BEGIN
		NEW(l); RETURN l
	END LogNew;

END O3bbHostUtil.
