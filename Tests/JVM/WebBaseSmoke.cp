MODULE WebBaseSmoke;
  IMPORT CPmain, Console, Strings := O3baseStrings, Types := O3baseTypes,
    Sets := O3baseSets, Scanners := O3baseScanners, Riders := O3baseRiders,
    Mappers := O3baseMappers, Wh := O3baseWebHttp, We := O3baseWebElements,
    O3baseWebElements2, O3baseWebElements3, O3baseWebElements4, O3baseWebObj;

  TYPE Writer = POINTER TO RECORD (Riders.Writer)
    text: ARRAY 512 OF CHAR; pos: INTEGER
  END;

  VAR w: Writer; f: Mappers.Formatter; csv: Mappers.CsvWriter;
      values: ARRAY 2 OF Types.StrPtr; out: ARRAY 64 OF CHAR;
      rd: Scanners.ReString; q: Wh.Query; v: Wh.QVal;

  PROCEDURE (w: Writer) Char(ch: CHAR);
  BEGIN
    ASSERT(w.pos < LEN(w.text) - 1);
    w.text[w.pos] := ch; INC(w.pos); w.text[w.pos] := 0X
  END Char;

BEGIN
  ASSERT(Strings.HexToInt("7fffffff") = MAX(INTEGER));
  ASSERT(Strings.HexToInt("-80000000") = MIN(INTEGER));
  ASSERT(Strings.HexToInt("xx") = 0);
  values[0] := Types.SpNew("alpha"); values[1] := Types.SpNew("beta");
  Sets.StrFromArr(values, ',', out); ASSERT(out$ = "alpha,beta");
  NEW(w); f := Mappers.FormatterNew(w);
  We.WrAttr(f, "title", "a&b"); We.WrAttrB(f, "checked", TRUE);
  We.WrAttrI(f, "size", 32);
  ASSERT(w.text$ = ' title="a&amp;b" checked="checked" size="32"');
  w.pos := 0; w.text[0] := 0X;
  csv.ConnectTo(w); csv.Col("alpha"); csv.Row;
  ASSERT((w.pos >= 2) & (w.text[w.pos-2] = 0DX) & (w.text[w.pos-1] = 0AX));
  NEW(rd); rd.s := Types.SpNew("q=hello%20world&x=3&x=4");
  NEW(q); q.ParseEncoded(rd);
  v := q.Get("q"); ASSERT(v # NIL); ASSERT(v.sp$ = "hello world");
  v := q.Get("x"); ASSERT(v # NIL); ASSERT(v.sp$ = "3");
  v := v.Next(); ASSERT(v # NIL); ASSERT(v.sp$ = "4");
  Console.WriteString("O3 JVM web base OK"); Console.WriteLn
END WebBaseSmoke.
