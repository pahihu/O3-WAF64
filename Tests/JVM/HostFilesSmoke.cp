MODULE HostFilesSmoke;
  IMPORT CPmain, Console, H := O3hostFiles, J := O3bbHostFiles, F := O3baseFiles,
    D := O3baseDates, IO := java_io;
  VAR f, other: H.File; r, r2: F.Reader; w: F.Writer;
      data, receive: ARRAY 8 OF BYTE; b: BYTE; n,i: INTEGER;
      info: H.FileInfo; dir: H.DirInfo; path: IO.File; temp: F.File;
BEGIN
  H.Set(J.New());
  path := IO.File.Init(MKSTR("host-files-smoke")); ASSERT(path.mkdir());
  f := H.factory.FileNew("host-files-smoke/data.bin"); ASSERT(f # NIL);
  other := H.factory.FileOpen("host-files-smoke/data.bin",FALSE); ASSERT(other = NIL);
  w := f.WrNew(); data[2] := -128; data[3] := -1; data[4] := 127;
  w.Block(data,2,3); ASSERT((w.Pos() = 3) & (f.Len() = 3));
  w.PosSet(1); w.Byte(42); f.Flush; ASSERT(f.Len() = 3);
  r := f.RdNew(); r2 := f.RdNew();
  r.Byte(b); ASSERT((b = -128) & ~r.end);
  r2.PosSet(2); r2.Byte(b); ASSERT(b = 127);
  r.Byte(b); ASSERT(b = 42); r2.Byte(b); ASSERT(r2.end);
  r.PosSet(0); r.Block(receive,3,5,n);
  ASSERT((n = 3) & r.end & (r.Pos() = 3));
  ASSERT((receive[2] = 0) & (receive[3] = -128) & (receive[4] = 42) & (receive[5] = 127));
  f.Close; f.Close;
  ASSERT(H.factory.FileExists("host-files-smoke/data.bin"));
  info := H.factory.FileList("host-files-smoke");
  ASSERT((info # NIL) & (info.name = "data.bin") & (info.len = 3) & (info.modified.year > 2000));
  H.factory.Rename("host-files-smoke","data.bin","renamed.bin");
  f := H.factory.FileOpen("host-files-smoke/renamed.bin",TRUE); ASSERT(f # NIL);
  r := f.RdNew(); r.Block(receive,0,3,n); ASSERT((n = 3) & (receive[1] = 42)); f.Close;
  ASSERT(H.factory.FileOpen("host-files-smoke/data.bin",TRUE) = NIL);
  temp := H.factory.Temp(); ASSERT(temp # NIL); w := temp.WrNew(); w.Byte(17);
  ASSERT(temp.Len() = 1); temp(H.File).Close;
  dir := H.factory.DirList("."); WHILE (dir # NIL) & (dir.name # "host-files-smoke") DO dir := dir.next END;
  ASSERT(dir # NIL);
  H.factory.Delete("host-files-smoke/renamed.bin");
  H.factory.Delete("host-files-smoke"); ASSERT(~path.exists());
  Console.WriteString("O3 JVM random access files OK"); Console.WriteLn
END HostFilesSmoke.
