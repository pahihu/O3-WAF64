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

MODULE O3bbDev;		(* äöüßÄÖÜ *)
(** BlackBox Development Tools *)
(** Extensions
	Scanner + Parser für AutoDoc / HTML Display
		own modules
*)
(* History
2008-07-23	wb	framework changes
2008-05-14	wb	CompileList added
2008-05-07	wb	adaption to framework-changes, removed license-copy-mechanism
2008-04-23	wb	adaption to modified Files
2008-02-10	wb	Start + Stop added
2007-08-22	wb	adaption to modified imports
2007-07-26	wb	modified behaviour
2007-07-25	wb	licensePathAndName added
2007-07-19	wb	Call added
10.11.2006	wb	UTF-8 Unterstützung
03.11.2006	wb	Modifikation für GPL-Lizenz (unfertig)
24.10.2005	wb	StartCompileAction schreibt ins Log
01.04.2005	wb	added licence-constant
24.08.2004	wb	Compile-Action cycle set to 3 seconds
13.08.2004	wb	check vs. old O3stdDev
10.07.2003	wb	cycle time set to 5 seconds
23.05.2003	wb	CompileAction (from P-Version), only convert *.cp Files
22.04.2003	wb	extended for GpToMod
17.04.2003	wb	extended CopyToGp Converts Tab to Double-Space
15.04.2003	wb	First Version
*)
IMPORT
	DevCompiler64,
	DevMarkers,
	DevProfiler,
	Dialog,
	BBFiles := Files,
	Kernel,
	Sequencers,
	Services,
	StdCmds,
	StdLog,
	Str := Strings,
	TCo := TextControllers,
	TMa := TextMappers,
	TMo := TextModels,
	TVi := TextViews,
	Views,
	Dates := O3baseDates,
	Files := O3baseFiles,
	Strings := O3baseStrings,
	HFiles := O3hostFiles;

CONST
	copyright* = Files.copyright;
	license* = Files.license;

TYPE
	CompileAction = POINTER TO RECORD (Services.Action) END;

VAR start, stop : LONGINT; profile : BOOLEAN;

PROCEDURE Start* (startProfiler : INTEGER);
	BEGIN
		profile := startProfiler # 0;
		IF profile THEN DevProfiler.Start END;
		start := Kernel.Time();
	END Start;

PROCEDURE Stop*;
	BEGIN
		stop := Kernel.Time();
		StdLog.String("O3bbDev ");
		StdLog.Int(stop - start);
		StdLog.String(" msec");
		StdLog.Ln;
		IF profile THEN DevProfiler.Stop; DevProfiler.ShowProfile END;
	END Stop;

PROCEDURE Call* (startProfiler : INTEGER; IN proc : ARRAY OF CHAR);
(* Similar to Dialog.Call but with time count and profiling *)
	VAR res : INTEGER;
	BEGIN
		Start(startProfiler);
		Dialog.Call(proc,"",res);
		Stop;
	END Call;

PROCEDURE CaretPos*;
(* Get the Row-Position of the Caret in current Text-Focus and Display Status-Line *)
	VAR pos : INTEGER; controller : TCo.Controller; rd : TMo.Reader; num : ARRAY 256 OF CHAR;
	BEGIN
		(* Get Row-Pos of Caret/ErrorMark and Display *)
		controller := TCo.Focus();
		IF controller # NIL THEN
			rd := controller.text.NewReader(NIL); rd.SetPos(0); pos := 0;
			WHILE rd.Pos() < controller.CaretPos() DO
				rd.Read; IF rd.char = TMo.line THEN INC(pos) END;
			END;
			Str.IntToString(pos+1,num); (* First Line is Line 1 *)
			Dialog.ShowStatus("Caret at row " + num);
		ELSE
			Dialog.ShowStatus("Focus View is no text");
		END;
	END CaretPos;

PROCEDURE CompileList* (IN pathAndName : ARRAY OF CHAR);
	BEGIN
		StdCmds.OpenBrowser(pathAndName,"CompileList");
		StdCmds.SelectAll;
		DevCompiler64.CompileModuleList;
		StdCmds.CloseDialog;
	END CompileList;

PROCEDURE (a : CompileAction) Do-;
(* Check if there are newer CP-Files (than ODC-Files), do conversion and compilation *)
	VAR
		locinfo : BBFiles.LocInfo;	(* Subsystems *)
		s, d : RECORD			(* Source and Destination *)
			loc : BBFiles.Locator;	(* File-Dir *)
			info : BBFiles.FileInfo;	(* File-List *)
			s : Dates.Stamp;
		END;
		fi : BBFiles.FileInfo;
		name, prefix, suffix : BBFiles.Name;
		pos : INTEGER;
		compile : BOOLEAN;
		text : TMo.Model;
		f : TMa.Formatter;
		error : BOOLEAN;

	PROCEDURE Read (IN path : ARRAY OF CHAR);
	(* Read + Append File to Source-Text *)
		VAR file : HFiles.File; rd : Files.Reader; ch : CHAR;
		BEGIN
			file := HFiles.factory.FileOpen(path,TRUE);
			IF file # NIL THEN
				rd := file.RdNew();
				LOOP
					rd.Char(ch);
					IF rd.end THEN EXIT END;
					CASE ch OF
						00X .. 08X : (* Do nothing *)
					|	09X : f.WriteTab
					|	0AX : f.WriteLn
					|	0BX .. 1FX :  (* Do nothing *)
					ELSE f.rider.WriteChar(ch)
					END;
				END;
				file.Close;
			END;
		END Read;

	BEGIN
		locinfo := BBFiles.dir.LocList(BBFiles.dir.This(""));	(* Subsystem-Dirs *)
		WHILE locinfo # NIL DO
			s.loc := BBFiles.dir.This(locinfo.name + "/ModTxt"); s.info := BBFiles.dir.FileList(s.loc);
			d.loc := BBFiles.dir.This(locinfo.name + "/Mod"); d.info := BBFiles.dir.FileList(d.loc);
			WHILE s.info # NIL DO
				Str.Find(s.info.name,locinfo.name,0,pos);
				IF pos = 0 THEN
					(* Subsys-Name entfernen *)
					Str.Extract(s.info.name,LEN(locinfo.name$),LEN(s.info.name$)-LEN(locinfo.name$),name)
				ELSE
					name := s.info.name$;
				END;
				HFiles.SplitFileName(name,prefix,suffix); Strings.Lower(suffix);
				IF suffix = "cp" THEN
					name := prefix + ".odc";
					fi := d.info; WHILE (fi # NIL) & (fi.name # name) DO fi := fi.next END;
					compile := FALSE;
					IF (fi = NIL) THEN
						(* Kein ODC-File vorhanden *)
						compile := TRUE;
					ELSIF (fi # NIL) & (fi.name = name) THEN
						(* ODC-File gefunden, Datum prüfen *)
						s.s.year := s.info.modified.year; s.s.month := s.info.modified.month; s.s.day := s.info.modified.day;
						s.s.hour := s.info.modified.hour; s.s.minute := s.info.modified.minute; s.s.second := s.info.modified.second;
						d.s.year := fi.modified.year; d.s.month := fi.modified.month; d.s.day := fi.modified.day;
						d.s.hour := fi.modified.hour; d.s.minute := fi.modified.minute; d.s.second := fi.modified.second;
						s.s.msec := 0; d.s.msec := 0;
						IF s.s.Compare(d.s) >= 0 THEN compile := TRUE END;
					END;
					IF compile THEN
						text := TMo.dir.New(); f.ConnectTo(text);
						Read(locinfo.name + "/ModTxt/" + s.info.name);
						Views.RegisterView(TVi.dir.New(text),d.loc,name);
						(* Compile *)
						DevCompiler64.CompileText(text,0,error);
						IF error THEN
							(* Open View, Jump to first error, make error mark display text, set Text to Clean for easy closing *)
							Views.OpenView(TVi.dir.New(text));
							DevMarkers.NextError; DevMarkers.ToggleCurrent;
							text.Domain().GetSequencer()(Sequencers.Sequencer).SetDirty(FALSE);
							CaretPos; (* Display Caret Pos *)
						END;
					END;
				END;
				s.info := s.info.next;
			END;
			locinfo := locinfo.next;
		END;
		Services.DoLater(a,Services.Ticks() + 3 * Services.resolution); (* delay to prevent double compilation / reduce system load *)
	END Do;

PROCEDURE StartCompileAction*;
(* Start the CompileAction, which calls itself forever again *)
	VAR a : CompileAction;
	BEGIN
		NEW(a); Services.DoLater(a,Services.now);
		Dialog.ShowStatus("O3bbDev: CompileAction started");
		StdLog.String("O3bbDev: CompileAction started"); StdLog.Ln;
	END StartCompileAction;

END O3bbDev.
