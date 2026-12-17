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

MODULE O3bbStartup;		(* äöüßÄÖÜ *)
(** Startup and Initialization of the BlackBox, Continuation of Config.Setup
	Preferably Config.Setup should have a Dialog.Call("O3bbStartup.Start","",res) at the end
*)
(* History
2008-08-29	wb	default log-levle for Non-Dev now warn
2008-08-14	wb	default log-level for Dev-Version now logDebug
2008-05-08	wb	CallAsync removed, now in O3bbWin
2008-05-07	wb	BindHost moved to begin-part
2008-04-26	wb	BindHost also calls Files.Set
2008-04-08	wb	O3hostMath removed, currently not needed
2008-04-02	wb	O3hostMath added
2008-03-11	wb	ConfigStd added
2008-02-08	wb	small modifications
2007-08-23	wb	adaption to modified ConfigRead
2007-08-22	wb	adaption to modified imports
2007-07-25	wb	subsituted O3bbVersion by O3bbConfig
2007-06-16	wb	added Proc Config
2007-06-15	wb	re-enabled SqlDb
2007-06-14	wb	removed TLog
2007-05-08	wb	adaption to modified Types.Log
2007-03-30	wb	modified Types.Log implementation
*)
IMPORT
	Dialog,
	Meta,
	Services,
	Files := O3baseFiles,
	Log := O3baseLog,
	Strings := O3baseStrings,
	HFiles := O3hostFiles,
	HNet := O3hostNet,
	HReflect := O3hostReflect,
 	HSqlDb := O3hostSqlDb,
	HUtil := O3hostUtil,
	SFiles := O3stdFiles,
	BConfig := O3bbConfig,
	O3bbHostFiles,
	O3bbHostNet,
	O3bbHostReflect,
	O3bbHostUtil,

	O3bbMeta;

CONST
	copyright* = Strings.copyright;
	license* = Strings.license;
	module = "O3bbStartup";

TYPE
	Action = POINTER TO RECORD (Services.Action) END;	(* Delayed Startup, after System is fully initialized *)

VAR start : BOOLEAN;	(* prevent multiple calls of Start *)

PROCEDURE Config* (IN pathAndName : ARRAY OF CHAR);
(* Read Configuration File and Set global Vars using Meta, call Commands using Dialog.Call *)
	CONST proc = module + ".Config";
	VAR c : SFiles.Config; i : INTEGER;

	PROCEDURE Do(IN key, val : ARRAY OF CHAR);
	(* Determine if key is a global Variable or Procedure-Call and act accordingly *)
		VAR i, res : INTEGER; item : Meta.Item;
		BEGIN
			i := 0; WHILE (key[i] # 0X) & (key[i] # ".") DO INC(i) END;
			IF (key[i] = ".") THEN
				(* Module-Name Found *)
				INC(i);
				WHILE (key[i] # 0X) & (key[i] # "(") & (key[i] # ";") & (key[i] # ".") & (key[i] # "[") DO
					INC(i)
				END;
				IF (key[i] = 0X) THEN
					Meta.LookupPath(key,item);
					IF item.obj = Meta.procObj THEN
						Dialog.Call(key,"",res);
						Log.Assert(res = 0,proc,"cmd " + key + " failed")
					ELSIF item.obj = Meta.varObj THEN
						IF item.vis = Meta.exported THEN
							O3bbMeta.PutVal(item,val)
						ELSE
							Log.Error(proc,"var " + key + " not exported")
						END
					ELSE Log.Error(proc,"key " + key + " not var or cmd")
					END;
				ELSIF (key[i] = "(") OR  (key[i] = ";") THEN
					(* Procedure Call *)
					Dialog.Call(key,"",res);
					Log.Assert(res = 0,proc,"cmd " + key + " failed")
				ELSE
					(* Variable Set *)
					Meta.LookupPath(key,item);
					IF item.Valid() & (item.obj = Meta.varObj) & (item.vis = Meta.exported) THEN
						O3bbMeta.PutVal(item,val)
					ELSE
						Log.Error(proc,"var " + key + " not valid / var / exported")
					END
				END;
			ELSE Log.Error(proc,"key " + key + " no qualident")
			END;
		END Do;

	BEGIN
		IF (pathAndName # "") & HFiles.factory.FileExists(pathAndName) THEN
			c.Read(pathAndName);
			IF c.key # NIL THEN
				FOR i := 0 TO LEN(c.key) - 1 DO
					Do(c.key[i],c.val[i])
				END
			END
		END
	END Config;

PROCEDURE ConfigStd*;
(* Read the Standard-Config Files *)
	BEGIN
		Config("ConfigPre.txt"); Config("Config.txt"); Config("ConfigPost.txt")
	END ConfigStd;

PROCEDURE Start*;
(* Preferably called by Config.Setup *)
	VAR a : Action;
	BEGIN
		IF ~start THEN
			(* Register Action für deferred Main-Start *)
			NEW(a); Services.DoLater(a,Services.now);
			start := TRUE;
		END;
	END Start;

PROCEDURE (a : Action) Do;
(* Main Startup-Routine *)
	VAR
		pos, res : INTEGER;
		par : ARRAY 1024 OF CHAR;
	BEGIN
		IF LEN(Dialog.commandLinePars$) = 0 THEN
			(* No /PAR Command-Line-Parameters given *)
			ConfigStd;
		ELSE
			(* Evaluate parameter *)
			pos := Strings.Find(Dialog.commandLinePars,"cmd",0);
			IF pos = 0 THEN
				(* Call Procedure
					The App does not stop running after calling the command.
					If desired Append Kernel.Quit(0) to the command
				*)
				Strings.Extract(Dialog.commandLinePars,3,LEN(Dialog.commandLinePars$) - 3,par);
				Strings.StripSpace(par);
				IF par # "" THEN
					Config("CmdPre.txt");
					Dialog.Call(par,"",res);
					IF res # 0 THEN Log.Error(module + ".Action.Do","cmd " + par + " failed") END;
					Config("CmdPost.txt");
				END;
			END;
			pos := Strings.Find(Dialog.commandLinePars,"batch",0);
			IF pos = 0 THEN
				(* Config / Batch *)
				Strings.Extract(Dialog.commandLinePars,5,LEN(Dialog.commandLinePars$) - 5,par);
				Strings.StripSpace(par);
				IF par # "" THEN
					Config("BatchPre.txt");
					Config(par);
					Config("BatchPost.txt");
				END;
			END;
		END;
	END Do;

BEGIN
	start := FALSE;		(* Start has not been called *)
	(* Bind abstract Interfaces to concrete implementations *)
	HFiles.Set(O3bbHostFiles.New()); Files.Set(HFiles.factory);
	HNet.Set(O3bbHostNet.New());
	HReflect.Set(O3bbHostReflect.New());

	HUtil.ClockSet(O3bbHostUtil.ClockNew());
	HUtil.OutSet(O3bbHostUtil.LogNew());
	HUtil.ErrSet(O3bbHostUtil.LogNew());
	Log.log.level := Log.warn;
	IF BConfig.developer THEN
		Log.log.level := Log.debug;
		Log.log.errorHalt := TRUE;
		Log.log.warnHalt := TRUE;
	END
END O3bbStartup.
