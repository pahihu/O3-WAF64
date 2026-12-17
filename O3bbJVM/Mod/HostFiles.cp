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

MODULE O3bbHostFiles;
(* Random-access file adapters. Shared files are read-only and opened only
   during I/O, so a dropped HTTP response does not retain a descriptor. *)
IMPORT H := O3hostFiles, F := O3baseFiles, D := O3baseDates,
  J := java_io, C := java_nio_channels, JL := java_lang, U := java_util;
CONST copyright* = H.copyright; license* = H.license;
TYPE
  Factory = POINTER TO LIMITED RECORD (H.Factory) END;
  File = POINTER TO LIMITED RECORD (H.File)
    path: J.File; handle: J.RandomAccessFile; lock: C.FileLock;
    shared, temporary, closed: BOOLEAN
  END;
  Reader = POINTER TO LIMITED RECORD (H.Reader)
    file: File; pos: INTEGER; active: J.RandomAccessFile
  END;
  Writer = POINTER TO LIMITED RECORD (H.Writer)
    file: File; pos: INTEGER
  END;

PROCEDURE Path(IN name: ARRAY OF CHAR): J.File;
BEGIN
  IF name = "" THEN RETURN J.File.Init(MKSTR(".")) END;
  RETURN J.File.Init(MKSTR(name$))
END Path;

PROCEDURE Stamp(millis: LONGINT; OUT s: D.Stamp);
  VAR c: U.Calendar;
BEGIN
  c := U.Calendar.getInstance(U.TimeZone.getTimeZone(MKSTR("UTC")));
  c.setTimeInMillis(millis);
  s.year := c.get(U.Calendar.YEAR); s.month := c.get(U.Calendar.MONTH)+1;
  s.day := c.get(U.Calendar.DAY_OF_MONTH); s.hour := c.get(U.Calendar.HOUR_OF_DAY);
  s.minute := c.get(U.Calendar.MINUTE); s.second := c.get(U.Calendar.SECOND);
  s.msec := c.get(U.Calendar.MILLISECOND)
END Stamp;

PROCEDURE CopyName(s: JL.String; OUT name: ARRAY OF CHAR): BOOLEAN;
  VAR i,n: INTEGER;
BEGIN
  n := s.length(); name := "";
  IF n >= LEN(name) THEN RETURN FALSE END;
  FOR i := 0 TO n-1 DO name[i] := s.charAt(i) END;
  name[n] := 0X; RETURN TRUE
END CopyName;

PROCEDURE (f: Factory) Delete(IN path: ARRAY OF CHAR);
  VAR ok: BOOLEAN;
BEGIN IF path # "" THEN ok := Path(path).delete() END END Delete;

PROCEDURE (f: Factory) Rename(IN path, oldName, newName: ARRAY OF CHAR);
  VAR from,to: J.File; ok: BOOLEAN;
BEGIN
  ASSERT((oldName # "") & (newName # ""),20);
  from := J.File.Init(Path(path),MKSTR(oldName$));
  to := J.File.Init(Path(path),MKSTR(newName$));
  ok := from.renameTo(to)
END Rename;

PROCEDURE (f: Factory) DirList(IN path: ARRAY OF CHAR): H.DirInfo;
  VAR list: POINTER TO ARRAY OF J.File; item,head,tail: H.DirInfo; i: INTEGER;
BEGIN
  head := NIL; tail := NIL; list := Path(path).listFiles();
  IF list # NIL THEN
    FOR i := 0 TO LEN(list)-1 DO
      IF list[i].isDirectory() THEN
        NEW(item);
        IF CopyName(list[i].getName(),item.name) THEN
          IF head = NIL THEN head := item ELSE tail.next := item END; tail := item
        END
      END
    END
  END;
  RETURN head
END DirList;

PROCEDURE (f: Factory) FileList(IN path: ARRAY OF CHAR): H.FileInfo;
  VAR list: POINTER TO ARRAY OF J.File; item,head,tail: H.FileInfo; i: INTEGER; len: LONGINT;
BEGIN
  head := NIL; tail := NIL; list := Path(path).listFiles();
  IF list # NIL THEN
    FOR i := 0 TO LEN(list)-1 DO
      IF list[i].isFile() THEN
        len := list[i].length();
        IF len <= MAX(INTEGER) THEN
          NEW(item);
          IF CopyName(list[i].getName(),item.name) THEN
            item.len := SHORT(len); Stamp(list[i].lastModified(),item.modified);
            IF head = NIL THEN head := item ELSE tail.next := item END; tail := item
          END
        END
      END
    END
  END;
  RETURN head
END FileList;

PROCEDURE (fi: File) Len(): INTEGER;
  VAR n: LONGINT;
BEGIN
  ASSERT(~fi.closed,20);
  IF fi.handle # NIL THEN n := fi.handle.length() ELSE n := fi.path.length() END;
  ASSERT((n >= 0) & (n <= MAX(INTEGER)),21);
  RETURN SHORT(n)
END Len;

PROCEDURE (fi: File) Flush;
BEGIN
  ASSERT(~fi.closed,20);
  IF fi.handle # NIL THEN fi.handle.getFD().sync() END
END Flush;

PROCEDURE (fi: File) Close;
  VAR ok: BOOLEAN;
BEGIN
  IF ~fi.closed THEN
    fi.closed := TRUE;
    IF fi.handle # NIL THEN fi.handle.close(); fi.handle := NIL; fi.lock := NIL END;
    IF fi.temporary THEN ok := fi.path.delete(); ASSERT(ok,20) END
  END
END Close;

PROCEDURE Open(fi: File; path: J.File; shared, create, temporary: BOOLEAN): H.File;
BEGIN
  fi.path := path; fi.temporary := temporary; fi.shared := shared;
  IF ~create & ~path.isFile() THEN RETURN NIL END;
  IF shared THEN
    fi.handle := J.RandomAccessFile.Init(path,MKSTR("r"));
    fi.handle.close(); fi.handle := NIL
  ELSE
    fi.handle := J.RandomAccessFile.Init(path,MKSTR("rw"));
    fi.lock := fi.handle.getChannel().tryLock();
    IF fi.lock = NIL THEN fi.Close; RETURN NIL END;
    IF create THEN fi.handle.setLength(0) END
  END;
  IF fi.Len() < 0 THEN fi.Close; RETURN NIL END;
  RETURN fi
RESCUE (x)
  fi.Close; RETURN NIL
END Open;

PROCEDURE (f: Factory) FileOpen(IN pathAndName: ARRAY OF CHAR; shared: BOOLEAN): H.File;
  VAR fi: File;
BEGIN
  IF pathAndName = "" THEN RETURN NIL END;
  NEW(fi); RETURN Open(fi,Path(pathAndName),shared,FALSE,FALSE)
END FileOpen;

PROCEDURE (f: Factory) FileNew(IN pathAndName: ARRAY OF CHAR): H.File;
  VAR fi: File;
BEGIN
  IF pathAndName = "" THEN RETURN NIL END;
  NEW(fi); RETURN Open(fi,Path(pathAndName),FALSE,TRUE,FALSE)
END FileNew;

PROCEDURE (f: Factory) Temp(): F.File;
  VAR fi: File; path: J.File;
BEGIN
  path := J.File.createTempFile(MKSTR("o3waf-"),MKSTR(".tmp"));
  path.deleteOnExit();
  NEW(fi); RETURN Open(fi,path,FALSE,TRUE,TRUE)
RESCUE (x)
  RETURN NIL
END Temp;

PROCEDURE (fi: File) RdNew(): F.Reader;
  VAR r: Reader;
BEGIN
  ASSERT(~fi.closed,20); NEW(r); r.file := fi; RETURN r
END RdNew;

PROCEDURE (fi: File) WrNew(): F.Writer;
  VAR w: Writer;
BEGIN
  ASSERT(~fi.closed & ~fi.shared,20);
  NEW(w); w.file := fi; w.pos := fi.Len(); RETURN w
END WrNew;

PROCEDURE (r: Reader) File(): F.File;
BEGIN RETURN r.file END File;

PROCEDURE (r: Reader) Pos(): INTEGER;
BEGIN RETURN r.pos END Pos;

PROCEDURE (r: Reader) PosSet(pos: INTEGER);
BEGIN
  ASSERT((pos >= 0) & (pos <= r.file.Len()),20);
  r.pos := pos; r.end := FALSE
END PosSet;

PROCEDURE Release(r: Reader);
BEGIN
  IF r.file.shared & (r.active # NIL) THEN r.active.close() END;
  r.active := NIL
END Release;

PROCEDURE (r: Reader) Block(VAR b: ARRAY OF BYTE; beg,len: INTEGER; OUT read: INTEGER);
  VAR n: INTEGER;
BEGIN
  ASSERT(~r.file.closed,20);
  ASSERT((beg >= 0) & (len >= 0) & (beg <= LEN(b)-len),21);
  read := 0;
  IF r.file.shared THEN r.active := J.RandomAccessFile.Init(r.file.path,MKSTR("r"))
  ELSE r.active := r.file.handle END;
  r.active.seek(r.pos);
  LOOP
    IF read >= len THEN EXIT END;
    n := r.active.read(b,beg+read,len-read);
    IF n <= 0 THEN EXIT END;
    INC(read,n)
  END;
  INC(r.pos,read); r.end := r.pos >= r.active.length();
  Release(r);
RESCUE (x)
  Release(r); THROW(x)
END Block;

PROCEDURE (r: Reader) Byte(OUT b: BYTE);
  VAR arr: ARRAY 1 OF BYTE; n: INTEGER;
BEGIN
  r.Block(arr,0,1,n); b := arr[0];
  (* Like BlackBox ReadByte, EOF is reported after an unsuccessful read. *)
  r.end := n = 0
END Byte;

PROCEDURE (w: Writer) File(): F.File;
BEGIN RETURN w.file END File;

PROCEDURE (w: Writer) Pos(): INTEGER;
BEGIN RETURN w.pos END Pos;

PROCEDURE (w: Writer) PosSet(pos: INTEGER);
BEGIN ASSERT((pos >= 0) & (pos <= w.file.Len()),20); w.pos := pos END PosSet;

PROCEDURE (w: Writer) Block(IN b: ARRAY OF BYTE; beg,len: INTEGER);
BEGIN
  ASSERT(~w.file.closed & ~w.file.shared,20);
  ASSERT((beg >= 0) & (len >= 0) & (beg <= LEN(b)-len),21);
  ASSERT(w.pos <= MAX(INTEGER)-len,22);
  w.file.handle.seek(w.pos); w.file.handle.write(b,beg,len); INC(w.pos,len)
END Block;

PROCEDURE (w: Writer) Byte(b: BYTE);
  VAR arr: ARRAY 1 OF BYTE;
BEGIN arr[0] := b; w.Block(arr,0,1) END Byte;

PROCEDURE New*(): H.Factory;
  VAR f: Factory;
BEGIN NEW(f); RETURN f END New;

END O3bbHostFiles.
