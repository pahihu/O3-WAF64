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
(* Explicit headless host initialization and standard configuration. *)
IMPORT HFiles := O3hostFiles, HNet := O3hostNet, HUtil := O3hostUtil,
  Log := O3baseLog, HReflect := O3hostReflect, O3bbHostReflect,
  O3bbHostFiles, O3bbHostNet, O3bbHostUtil, O3bbWebServer, O3bbHostSqlDbJdbc,
  O3bbWebDispatcher, O3bbWebClient,
  O3stdFiles, O3baseTypes, O3bbMeta, Meta, Dialog, StdInterpreter, JL := java_lang;
CONST copyright* = O3bbHostUtil.copyright; license* = O3bbHostUtil.license;
VAR initialized-: BOOLEAN;

PROCEDURE InitHosts*;
BEGIN
  IF ~initialized THEN
    StdInterpreter.Install;
    HFiles.Set(O3bbHostFiles.New());
    HReflect.Set(O3bbHostReflect.New());
    (* Keep O3baseFiles.memFactory for anonymous framework blobs while
       JVM finalization of temporary disk files is not implemented. *)
    HNet.Set(O3bbHostNet.New());
    O3bbHostSqlDbJdbc.Install;
    HUtil.ClockSet(O3bbHostUtil.ClockNew());
    HUtil.OutSet(O3bbHostUtil.LogNew()); HUtil.ErrSet(O3bbHostUtil.ErrNew());
    Log.log.level := Log.warn;
    initialized := TRUE
  END
END InitHosts;

PROCEDURE Config*(IN path: ARRAY OF CHAR);
  VAR c: O3stdFiles.Config; i,res: INTEGER; item: Meta.Item; key: JL.String; name: Meta.Name;
BEGIN
  InitHosts;
  IF ~HFiles.factory.FileExists(path) THEN RETURN END;
  c.Read(path);
  IF c.key = NIL THEN RETURN END;
  FOR i := 0 TO LEN(c.key)-1 DO
    key := MKSTR(c.key[i]$);
    Meta.Copy(key,name); Meta.LookupPath(name,item);
    IF (item.obj = Meta.procObj) OR (key.indexOf(ORD("(")) >= 0) OR
       (key.indexOf(ORD(";")) >= 0) THEN
      Dialog.Call(c.key[i],"configuration command failed",res);
      IF res # 0 THEN HALT(100) END
    ELSIF (item.obj IN {Meta.varObj,Meta.fieldObj}) & (item.vis = Meta.exported) THEN
      O3bbMeta.PutVal(item,c.val[i])
    ELSE
      Log.Error("O3bbStartup.Config","expected exported variable or command: " + name$);
      JL.System.err.println(MKSTR("O3bbStartup.Config: invalid key ").concat(key));
      HALT(100)
    END
  END
END Config;

PROCEDURE ConfigStd*;
BEGIN
  Config("ConfigPre.txt"); Config("Config.txt");
  IF HFiles.factory.FileExists("ConfigPost.txt") THEN Config("ConfigPost.txt")
  ELSE Config("App/ConfigPost.txt")
  END
END ConfigStd;

PROCEDURE Cycle*;
BEGIN
  O3bbWebServer.Cycle;
  O3bbWebDispatcher.Cycle;
  O3bbWebClient.Cycle
END Cycle;

PROCEDURE Shutdown*;
BEGIN
  O3bbWebClient.Stop;
  O3bbWebDispatcher.ActionStop;
  O3bbWebServer.ActionStop
END Shutdown;

END O3bbStartup.
