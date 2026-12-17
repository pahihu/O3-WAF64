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

MODULE O3bbHostFiles;		(* äöüßÄÖÜ *)
(** BlackBox-Implementation of O3hostFiles, with possible Windows specific parts *)
(* History
2008-07-23	wb	framework changes
2008-05-09	wb	Reader.ReadBlock modified to go around bug in HostPackedFiles
2008-04-27	wb	adaption to modified Files
2008-04-23	wb	adaption to modified Files
2007-08-22	wb	adaption to modified imports
2007-08-09	wb	modified Factory.FileOpen
2007-06-23	wb	added Factory.Rename
2007-05-10	wb	interface modifications
19.10.2005	wb	moved to the O3bb subsystem
18.05.2005	wb	debugging
29.04.2005	wb	adaption
28.04.2005	wb	adaption
19.04.2005	wb	File-Modification Date of packed files
				adaption to the modifiedInterface of O3HostFiles
01.04.2005	wb	added license-constant
16.08.2003	wb	first version
*)
IMPORT
	BBFiles := Files,
	SYSTEM, DarwinBootFiles, P := O3bbPosix, D := DarwinDateNative, Utf,
	
	Dates := O3baseDates,
	O3hostFiles,
	Strings := O3baseStrings;

CONST
	copyright* = O3hostFiles.copyright;
	license* = O3hostFiles.license;

TYPE
	Factory = POINTER TO LIMITED RECORD (O3hostFiles.Factory) END;

	File = POINTER TO RECORD (O3hostFiles.File)
		file : BBFiles.File;
	END;

	Reader = POINTER TO RECORD (O3hostFiles.Reader)
		file : File;
		rd : BBFiles.Reader;
	END;

	Writer = POINTER TO RECORD (O3hostFiles.Writer)
		file : File;
		wr : BBFiles.Writer;
	END;


PROCEDURE (f : Factory) Delete (IN path : ARRAY OF CHAR);
	VAR path2, name : ARRAY 256 OF CHAR; loc : BBFiles.Locator;
	BEGIN
		O3hostFiles.SplitPath(path,path2,name);
		loc := BBFiles.dir.This(path2);
		BBFiles.dir.Delete(loc,name$);
	END Delete;

PROCEDURE (f : Factory) DirList (IN path : ARRAY OF CHAR) : O3hostFiles.DirInfo;
	VAR loc : BBFiles.Locator; li : BBFiles.LocInfo; head, cur, new : O3hostFiles.DirInfo;
	BEGIN
		loc := BBFiles.dir.This(path$); li := BBFiles.dir.LocList(loc);
		WHILE li # NIL DO
			NEW(new);
			new.name := li.name$;
			IF cur # NIL THEN cur.next := new ELSE head := new END;
			cur := new;
			li := li.next;
		END;
		RETURN head
	END DirList;

PROCEDURE (f : Factory) FileList (IN path : ARRAY OF CHAR) : O3hostFiles.FileInfo;
	VAR loc : BBFiles.Locator; fi : BBFiles.FileInfo; head, cur, new : O3hostFiles.FileInfo;
        nativePath: ARRAY 4096 OF CHAR; utf8: ARRAY 16384 OF SHORTCHAR;
        attrs: P.AttrList; buf: ARRAY 32 OF BYTE; sec,nsec: LONGINT; count: INTEGER; tm: D.tm; res: INTEGER;
	BEGIN
		loc := BBFiles.dir.This(path$); fi := BBFiles.dir.FileList(loc);
		WHILE fi # NIL DO
			NEW(new);
			new.name := fi.name$;
			new.len := fi.length;
            (* FileList reports local time. Convert the physical file's mtime to UTC
               without opening or closing a possibly already-shared Files.File. *)
            IF DarwinBootFiles.GetLocatorPath(loc,nativePath) THEN
                IF LEN(nativePath$)+LEN(fi.name$)+2 <= LEN(nativePath) THEN
                    nativePath := nativePath + "/" + fi.name;
                    Utf.StringToUtf8(nativePath,utf8,res);
                    IF res = 0 THEN
                        (* getattrlist returns a 32-bit byte count followed by
                           the requested timespec, packed to a four-byte boundary. *)
                        attrs.bitmapcount := 5; attrs.reserved := 0; attrs.commonattr := P.ATTR_CMN_MODTIME;
                        attrs.volattr := 0; attrs.dirattr := 0; attrs.fileattr := 0; attrs.forkattr := 0;
                        res := P.getattrlist(utf8,attrs,SYSTEM.ADR(buf[0]),LONG(LEN(buf)),0);
                        IF res = 0 THEN
                            SYSTEM.GET(SYSTEM.ADR(buf[0]),count);
                            IF count >= 20 THEN
                                SYSTEM.GET(SYSTEM.ADR(buf[0])+4,sec); SYSTEM.GET(SYSTEM.ADR(buf[0])+12,nsec);
                                tm := D.gmtime(SYSTEM.ADR(sec));
                                IF tm # NIL THEN
                                    new.modified.year := tm.tm_year + 1900; new.modified.month := tm.tm_mon + 1;
                                    new.modified.day := tm.tm_mday; new.modified.hour := tm.tm_hour;
                                    new.modified.minute := tm.tm_min; new.modified.second := tm.tm_sec;
                                    new.modified.msec := SHORT(nsec DIV 1000000)
                                END
                            END
                        END
                    END
                END
            END;
			IF cur # NIL THEN cur.next := new ELSE head := new END;
			cur := new;
			fi := fi.next;
		END;
		RETURN head
	END FileList;

PROCEDURE (f : Factory) FileNew (IN path : ARRAY OF CHAR) : File;
	VAR path2, name, prefix, suffix : ARRAY 256 OF CHAR; loc : BBFiles.Locator;
		file : File; res : INTEGER;
	BEGIN
		O3hostFiles.SplitPath(path,path2,name);
		O3hostFiles.SplitFileName(name,prefix,suffix);
		loc := BBFiles.dir.This(path2);
		NEW(file);
		file.file := BBFiles.dir.New(loc,BBFiles.dontAsk);
		IF file.file = NIL THEN RETURN NIL END;
		file.file.Register(name$,suffix$,BBFiles.dontAsk,res);
		IF res = 0 THEN
			file.file := BBFiles.dir.Old(loc,name$,BBFiles.exclusive);
			IF file.file # NIL THEN RETURN file END;
		END;
		RETURN NIL
	END FileNew;

PROCEDURE (f : Factory) FileOpen (IN path : ARRAY OF CHAR; shared : BOOLEAN) : File;
	VAR path2, name : ARRAY 256 OF CHAR; loc : BBFiles.Locator; file : File;
	BEGIN
		O3hostFiles.SplitPath(path,path2,name);
		loc := BBFiles.dir.This(path2);
		NEW(file);
		IF name # "" THEN file.file := BBFiles.dir.Old(loc,name$,shared) END;
		IF file.file # NIL THEN RETURN file END;
		RETURN NIL
	END FileOpen;

PROCEDURE (f : Factory) Rename (IN path, oldName, newName : ARRAY OF CHAR);
	VAR loc : BBFiles.Locator;
	BEGIN
		ASSERT(oldName # "",20);
		ASSERT(newName # "",21);
		loc := BBFiles.dir.This(path);
		BBFiles.dir.Rename(loc,oldName$,newName$,BBFiles.dontAsk);
	END Rename;

PROCEDURE (f : Factory) Temp () : File;
	VAR file : File;
	BEGIN
		NEW(file);
		file.file := BBFiles.dir.Temp();
		IF file.file # NIL THEN RETURN file
		ELSE RETURN NIL
		END;
	END Temp;





PROCEDURE (f : File) Len () : INTEGER;
	BEGIN
		ASSERT(f.file # NIL,20); RETURN f.file.Length()
	END Len;

PROCEDURE (f : File) RdNew () : Reader;
	VAR rd : Reader;
	BEGIN
		ASSERT(f.file # NIL,20);
		NEW(rd);
		rd.file := f;
		rd.rd := f.file.NewReader(NIL);
		IF rd.rd # NIL THEN RETURN rd
		ELSE RETURN NIL
		END;
	END RdNew;

PROCEDURE (f : File) WrNew () : Writer;
	VAR wr : Writer;
	BEGIN
		ASSERT(f.file # NIL,20);
		NEW(wr);
		wr.file := f;
		wr.wr := f.file.NewWriter(NIL);
		IF wr.wr # NIL THEN RETURN wr
		ELSE RETURN NIL
		END;
	END WrNew;

PROCEDURE (f : File) Close;
	BEGIN
		ASSERT(f.file # NIL,20);
		f.file.Flush;
		f.file.Close;
		f.file := NIL;
	END Close;

PROCEDURE (f : File) Flush;
	BEGIN
		ASSERT(f.file # NIL,20);
		f.file.Flush;
	END Flush;




PROCEDURE (r : Reader) File () : File;
	BEGIN
		RETURN r.file
	END File;

PROCEDURE (r : Reader) Pos () : INTEGER;
	BEGIN
		RETURN r.rd.Pos()
	END Pos;

PROCEDURE (r : Reader) PosSet (pos : INTEGER);
	BEGIN
		r.rd.SetPos(pos); r.end := r.rd.eof
	END PosSet;

PROCEDURE (r : Reader) Byte (OUT b : BYTE);
	BEGIN
		r.rd.ReadByte(b); r.end := r.rd.eof
	END Byte;

PROCEDURE (r : Reader) Block (VAR b : ARRAY OF BYTE; beg, len : INTEGER; OUT read : INTEGER);
	BEGIN
		read := MIN(len,r.file.Len() - r.rd.Pos());
		IF read < 0 THEN read := 0 END;		(* There is a bug in HostPackedFiles which can lead to r.rd.Pos() > r.file.Len() *)
		IF read > 0 THEN r.rd.ReadBytes(b,beg,read) END;
		r.end := r.rd.Pos() >= r.file.Len();		(* r.rd.eof would be set anyway after trying to read the next byte *)
	END Block;



PROCEDURE (w : Writer) File () : File;
	BEGIN
		RETURN w.file
	END File;

PROCEDURE (w : Writer) Pos () : INTEGER;
	BEGIN
		RETURN w.wr.Pos()
	END Pos;

PROCEDURE (w : Writer) PosSet (pos : INTEGER);
	BEGIN
		w.wr.SetPos(pos)
	END PosSet;

PROCEDURE (w : Writer) Byte (b : BYTE);
	BEGIN
		w.wr.WriteByte(b)
	END Byte;

PROCEDURE (w : Writer) Block (IN b : ARRAY OF BYTE; beg, len : INTEGER);
	BEGIN
		w.wr.WriteBytes(b,beg,len)
	END Block;



PROCEDURE New* () : O3hostFiles.Factory;
	VAR f : Factory;
	BEGIN
		ASSERT(BBFiles.dir # NIL,20); NEW(f); RETURN f
	END New;

END O3bbHostFiles.
