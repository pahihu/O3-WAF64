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

MODULE O3bbHostUtil;
(** Headless JVM implementation of the original host utility interface. *)
IMPORT
  Dates := O3baseDates, O3hostUtil,
  JL := java_lang, JU := java_util, JIO := java_io;

CONST
  copyright* = O3hostUtil.copyright;
  license* = O3hostUtil.license;

TYPE
  Clock = POINTER TO RECORD (O3hostUtil.Clock) END;
  Log = POINTER TO RECORD (O3hostUtil.Log)
    stream: JIO.PrintStream
  END;

VAR tickOrigin: LONGINT;

PROCEDURE Stamp(utc: BOOLEAN; OUT s: Dates.Stamp);
  VAR c: JU.Calendar;
BEGIN
  IF utc THEN c := JU.Calendar.getInstance(JU.TimeZone.getTimeZone(MKSTR("UTC")))
  ELSE c := JU.Calendar.getInstance()
  END;
  s.year := c.get(JU.Calendar.YEAR);
  s.month := c.get(JU.Calendar.MONTH) + 1;
  s.day := c.get(JU.Calendar.DAY_OF_MONTH);
  s.hour := c.get(JU.Calendar.HOUR_OF_DAY);
  s.minute := c.get(JU.Calendar.MINUTE);
  s.second := c.get(JU.Calendar.SECOND);
  s.msec := c.get(JU.Calendar.MILLISECOND)
END Stamp;

PROCEDURE (c: Clock) Local(OUT s: Dates.Stamp);
BEGIN Stamp(FALSE,s) END Local;

PROCEDURE (c: Clock) Utc(OUT s: Dates.Stamp);
BEGIN Stamp(TRUE,s) END Utc;

PROCEDURE (c: Clock) Ticks(): LONGINT;
BEGIN RETURN (JL.System.nanoTime() - tickOrigin) DIV 1000000 END Ticks;

PROCEDURE ClockNew*(): O3hostUtil.Clock;
  VAR c: Clock;
BEGIN NEW(c); RETURN c END ClockNew;

PROCEDURE (l: Log) Char(ch: CHAR);
BEGIN l.stream.print(ch) END Char;

PROCEDURE (l: Log) Ln;
BEGIN l.stream.println(); l.stream.flush() END Ln;

PROCEDURE (l: Log) Str(IN s: ARRAY OF CHAR);
BEGIN l.stream.print(MKSTR(s$)) END Str;

PROCEDURE LogNew*(): O3hostUtil.Log;
  VAR l: Log;
BEGIN NEW(l); l.stream := JL.System.out; RETURN l END LogNew;

PROCEDURE ErrNew*(): O3hostUtil.Log;
  VAR l: Log;
BEGIN NEW(l); l.stream := JL.System.err; RETURN l END ErrNew;

BEGIN
  tickOrigin := JL.System.nanoTime()
END O3bbHostUtil.
