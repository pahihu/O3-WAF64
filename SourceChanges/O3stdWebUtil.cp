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

MODULE O3stdWebUtil;		(* äöüßÄÖÜ *)
(** Tools and Utilities for Web Applications *)
(* History
2008-10-11	wb	adaption
2008-08-27	wb	added Connection
2008-07-18	wb	cacheControl for default added
2008-04-27	wb	adaption to modfied WebHttp
2008-02-22	wb	modification, Cache-Control max-age added
2007-08-22	wb	adaption to modiefied imports
2007-05-10	wb	adaption to modified imports
10.11.2006	wb	adaption to changed O3baseWebHttp (no adaption necessary)
02.05.2005	wb	modified beahviour
29.04.2005	wb	adaption to modified Strings
28.04.2005	wb	adaption to modified Strings
19.04.2005	wb	first version
*)

IMPORT
	Buffers := O3baseBuffers,
	Files := O3baseFiles,
	Lists := O3baseLists,
	Riders := O3baseRiders,
	Strings := O3baseStrings,
	Wh := O3baseWebHttp,
	Wu := O3baseWebUtil,
	HFiles := O3hostFiles,
	HNet := O3hostNet;

CONST
	copyright* = Riders.copyright;
	license* = Riders.license;

TYPE
	Output = POINTER TO RECORD (Lists.Simple)
		rd : Riders.ReaderExt;	(* Buffer / File -> Network *)
	END;

	Connection* = POINTER TO EXTENSIBLE RECORD
		stream* : HNet.Stream;
		in : RECORD
			wr : Buffers.Writer;	(* Network -> Buffer *)
			rd : Wh.Reader;		(* Buffer -> HTTP-Msg *)
		END;
		out : Output;
	END;

VAR cacheControl* : ARRAY 256 OF CHAR;	(* used by ResponseFile *)

PROCEDURE (s : Output) TypeCheck (x : Lists.Simple) : BOOLEAN;
	BEGIN
		ASSERT(x # NIL,20); RETURN x IS Output
	END TypeCheck;

PROCEDURE (s : Output) Next () : Output;
	BEGIN
		IF (s.next # NIL) THEN RETURN s.next(Output) ELSE RETURN NIL END
	END Next;



PROCEDURE (c : Connection) Clear*,NEW;
(* (re)initialize Connection, discards all not / partial send / recieved Messages *)
	BEGIN
		c.in.wr := Buffers.WrNew(); c.in.rd.ConnectTo(c.in.wr.RdNew());
		c.out := NIL;
	END Clear;

PROCEDURE (c : Connection) Write* (msg : Wh.HttpMsg),NEW;
(* Write HTTP-Message to Buffer / create Readers *)
	VAR out : Output; wr : Buffers.Writer;
	BEGIN
		ASSERT(msg # NIL,20);
		NEW(out); wr := Buffers.WrNew(); out.rd := wr.RdNew(); msg.Write(wr,FALSE);
		IF c.out = NIL THEN c.out := out ELSE c.out.AddTail(out) END;
		IF msg.body # NIL THEN NEW(out); out.rd := msg.body.RdNew(); c.out.AddTail(out) END;
	END Write;

PROCEDURE (c : Connection) Cycle* (OUT send, receive, outEmpty : BOOLEAN) : Wh.HttpMsg,NEW;
(* read + write Network *)
	VAR buf : ARRAY 8192 OF BYTE; read, written : INTEGER; rd : Riders.ReaderExt;
	BEGIN
		send := FALSE; receive := FALSE;
		(* Write Output-Data to the Stream *)
		read := 0; written := 0;
		WHILE (c.stream # NIL) & c.stream.IsConnected() & (c.out # NIL) & (read = written) DO
			IF c.out.rd IS Buffers.Reader THEN rd := c.out.rd(Buffers.Reader).Copy() ELSE rd := c.out.rd END;
			rd.Block(buf,0,LEN(buf),read);
			IF read > 0 THEN
				c.stream.Write(buf,0,read,written);
				IF written > 0 THEN send := TRUE END;
				WITH rd : Buffers.Reader DO
					IF written = read THEN c.out.rd := rd
					ELSIF written > 0 THEN c.out.rd(Buffers.Reader).Skip(written)
					END;
				|	rd : Files.Reader DO
					IF written < read THEN rd.PosSet(rd.Pos() - read + written) END;
				END;
			ELSE written := 0
			END;
			IF c.out.rd.end THEN c.out := c.out.Next() END;
		END;
		outEmpty := c.out = NIL;
		(* Read Stream *)
		read := LEN(buf);
		WHILE (c.stream # NIL) & c.stream.IsConnected() & (read = LEN(buf)) DO
			c.stream.Read(buf,0,LEN(buf),read); c.in.wr.Block(buf,0,read);
			IF read > 0 THEN receive := TRUE END;
		END;
		IF receive THEN RETURN c.in.rd.Read() END;
		RETURN NIL
	END Cycle;



PROCEDURE ResponseFile* (IN pathAndName : ARRAY OF CHAR) : Wh.Response;
(* Create a Response out of a file *)
	VAR rs : Wh.Response; file : HFiles.File; fi : HFiles.FileInfo;
		path, name, prefix, suffix, str : ARRAY 256 OF CHAR;
	BEGIN
		ASSERT(pathAndName # "",20);
		ASSERT(HFiles.factory # NIL,21);
		file := HFiles.factory.FileOpen(pathAndName,TRUE);
		IF file # NIL THEN
			NEW(rs); rs.SetDefault;
			(* General-Header *)
			rs.cacheControl := cacheControl$;
			(* File modification Date *)
			HFiles.SplitPath(pathAndName,path,name);
			fi := HFiles.factory.FileList(path);
			Strings.Lower(name);
			IF fi # NIL THEN str := fi.name$; Strings.Lower(str) END;
			WHILE (fi # NIL) & (str # name) DO
				fi := fi.next;
				IF fi # NIL THEN str := fi.name$; Strings.Lower(str) END;
			END;
			IF (fi # NIL) THEN rs.lastModified := fi.modified END;
			(* Data *)
			HFiles.SplitFileName(name,prefix,suffix);
			Wu.ContentTypeGet(suffix,rs.contentType);
			rs.body := file; rs.contentLength := file.Len();
			RETURN rs
		ELSE
			RETURN NIL
		END;
	END ResponseFile;

BEGIN
	cacheControl := "max-age=86400";		(* 1 day default expiration *)
END O3stdWebUtil.
