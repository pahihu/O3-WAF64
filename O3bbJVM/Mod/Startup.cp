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

MODULE O3bbStartup;
(* Explicit headless host initialization. Config/ConfigStd and
   the original AppStartup are added once configuration is ported. *)
IMPORT HFiles := O3hostFiles, HNet := O3hostNet, HUtil := O3hostUtil,
  Log := O3baseLog, HReflect := O3hostReflect, O3bbHostReflect, O3bbHostFiles, O3bbHostNet, O3bbHostUtil, O3bbWebServer;
CONST copyright* = O3bbHostUtil.copyright; license* = O3bbHostUtil.license;
VAR initialized-: BOOLEAN;

PROCEDURE InitHosts*;
BEGIN
  IF ~initialized THEN
    HFiles.Set(O3bbHostFiles.New());
    HReflect.Set(O3bbHostReflect.New());
    (* Keep O3baseFiles.memFactory for anonymous framework blobs while
       JVM finalization of temporary disk files is not implemented. *)
    HNet.Set(O3bbHostNet.New());
    HUtil.ClockSet(O3bbHostUtil.ClockNew());
    HUtil.OutSet(O3bbHostUtil.LogNew()); HUtil.ErrSet(O3bbHostUtil.ErrNew());
    Log.log.level := Log.warn;
    initialized := TRUE
  END
END InitHosts;

PROCEDURE Shutdown*;
BEGIN
  O3bbWebServer.ActionStop
END Shutdown;

END O3bbStartup.
