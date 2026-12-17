MODULE Meta;
(* Headless record reflection using exported GPCP symbol metadata.
   No access to private Java members or arbitrary class construction. *)
IMPORT JL := java_lang, JR := java_lang_reflect, JU := java_util, JIO := java_io;
CONST
  boolTyp*=1; sCharTyp*=2; charTyp*=3; byteTyp*=4; sIntTyp*=5; intTyp*=6;
  longTyp*=7; sRealTyp*=8; realTyp*=9; setTyp*=10; arrTyp*=11; recTyp*=12;
  ptrTyp*=13; anyRecTyp*=14; anyPtrTyp*=15; readOnly*=1;
TYPE
  Name* = ARRAY 256 OF CHAR;
  Item* = RECORD
    typ*, vis*: INTEGER;
    owner: JL.Object;
    field: JR.Field;
    index: INTEGER;
    q: JL.String
  END;
  Names* = POINTER TO ARRAY OF JL.String;
VAR props: JU.Properties;

PROCEDURE Get(prefix, q: JL.String): JL.String;
BEGIN
  IF q = NIL THEN RETURN NIL END;
  RETURN props.getProperty(prefix.concat(q))
END Get;

PROCEDURE Canon(q: JL.String): JL.String;
  VAR a: JL.String;
BEGIN
  IF q = NIL THEN RETURN NIL END;
  a := Get(MKSTR("A."),q);
  WHILE a # NIL DO q := a; a := Get(MKSTR("A."),q) END;
  RETURN q
END Canon;

PROCEDURE Kind(q: JL.String): INTEGER;
  VAR s: JL.String;
BEGIN
  s := Get(MKSTR("K."),Canon(q));
  IF s = NIL THEN RETURN 0 END;
  RETURN JL.Integer.parseInt(s)
END Kind;

PROCEDURE Copy*(s: JL.String; OUT dest: ARRAY OF CHAR);
  VAR i,n: INTEGER;
BEGIN
  dest[0] := 0X;
  IF s # NIL THEN
    n := MIN(s.length(),LEN(dest)-1);
    FOR i := 0 TO n-1 DO dest[i] := s.charAt(i) END;
    dest[n] := 0X
  END
END Copy;

PROCEDURE (IN i: Item) Valid*(): BOOLEAN, NEW;
BEGIN RETURN i.typ # 0 END Valid;

PROCEDURE (IN i: Item) Ref(): JL.Object, NEW;
BEGIN
  IF i.field # NIL THEN RETURN i.field.get(i.owner) END;
  IF i.index >= 0 THEN RETURN JR.Array.get(i.owner,i.index) END;
  RETURN i.owner
END Ref;

PROCEDURE GetItem*(obj: ANYPTR; OUT i: Item);
BEGIN
  i.typ := 0; i.owner := NIL; i.field := NIL; i.index := -1; i.vis := 2;
  IF obj = NIL THEN RETURN END; i.owner := obj(JL.Object);
  i.q := Get(MKSTR("J."),i.owner.getClass().getName());
  IF i.q # NIL THEN i.typ := recTyp END
END GetItem;

PROCEDURE NewNamed*(IN name: ARRAY OF CHAR): ANYPTR;
  VAR s: JL.String; c: JL.Class;
BEGIN
  s := Get(MKSTR("N."),Canon(MKSTR(name$)));
  IF s = NIL THEN RETURN NIL END;
  c := JL.Class.forName(s); RETURN c.newInstance()
RESCUE (x)
  RETURN NIL
END NewNamed;

PROCEDURE (IN i: Item) TypeName*(OUT name: ARRAY OF CHAR), NEW;
BEGIN Copy(i.q,name) END TypeName;

PROCEDURE (IN i: Item) Len*(): INTEGER, NEW;
BEGIN
  IF i.typ # arrTyp THEN RETURN 0 END;
  RETURN JR.Array.getLength(i.Ref())
END Len;

PROCEDURE (IN i: Item) Index*(idx: INTEGER; OUT e: Item), NEW;
BEGIN
  e.typ := 0;
  IF (idx < 0) OR (idx >= i.Len()) THEN RETURN END;
  e.owner := i.Ref(); e.field := NIL; e.index := idx; e.vis := i.vis;
  e.q := Get(MKSTR("E."),Canon(i.q)); e.typ := Kind(e.q)
END Index;

PROCEDURE (IN i: Item) Lookup*(IN name: ARRAY OF CHAR; OUT f: Item), NEW;
  VAR q,k,t: JL.String;
BEGIN
  f.typ := 0;
  IF i.typ # recTyp THEN RETURN END;
  q := Canon(i.q);
  WHILE q # NIL DO
    k := q.concat(MKSTR(".")).concat(MKSTR(name$));
    t := Get(MKSTR("F."),k);
    IF t # NIL THEN
      f.owner := i.Ref(); f.field := f.owner.getClass().getField(MKSTR(name$));
      f.index := -1; f.q := t; f.typ := Kind(t); f.vis := i.vis;
      IF Get(MKSTR("V."),k) # NIL THEN f.vis := readOnly END;
      RETURN
    END;
    q := Canon(Get(MKSTR("B."),q))
  END
RESCUE (x)
  f.typ := 0
END Lookup;

PROCEDURE AllNames(q: JL.String): JL.String;
  VAR own, base: JL.String;
BEGIN
  q := Canon(q);
  IF q = NIL THEN RETURN MKSTR("") END;
  own := Get(MKSTR("L."),q); IF own = NIL THEN own := MKSTR("") END;
  base := AllNames(Get(MKSTR("B."),q));
  IF base.length() = 0 THEN RETURN own END;
  IF own.length() = 0 THEN RETURN base END;
  RETURN base.concat(MKSTR(",")).concat(own)
END AllNames;

PROCEDURE (IN i: Item) FieldNames*(): Names, NEW;
  VAR s: JL.String; a: Names;
BEGIN
  IF i.typ # recTyp THEN RETURN NIL END;
  s := AllNames(i.q);
  IF s.length() = 0 THEN RETURN NIL END;
  RETURN s.split(MKSTR(","))
END FieldNames;

PROCEDURE (IN i: Item) Writable(), NEW;
BEGIN ASSERT(i.vis > readOnly) END Writable;

PROCEDURE (IN i: Item) PtrVal*(): ANYPTR, NEW;
BEGIN RETURN i.Ref() END PtrVal;
PROCEDURE (IN i: Item) PutPtrVal*(v: ANYPTR), NEW;
  VAR p: JL.Object;
BEGIN
  i.Writable; IF v = NIL THEN p := NIL ELSE p := v(JL.Object) END;
  IF i.field # NIL THEN i.field.set(i.owner,p) ELSE JR.Array.set(i.owner,i.index,p) END
END PutPtrVal;

PROCEDURE (IN i: Item) GetStringVal*(OUT s: ARRAY OF CHAR; OUT ok: BOOLEAN), NEW;
  VAR n,k: INTEGER; a: JL.Object; ch: CHAR;
BEGIN
  ok := FALSE; s[0] := 0X;
  IF (i.typ # arrTyp) OR (Kind(Get(MKSTR("E."),Canon(i.q))) # charTyp) THEN RETURN END;
  n := i.Len(); a := i.Ref(); k := 0;
  WHILE k < n DO
    ch := JR.Array.getChar(a,k);
    IF ch = 0X THEN ok := TRUE; RETURN END;
    IF k = LEN(s)-1 THEN RETURN END;
    s[k] := ch; INC(k); s[k] := 0X
  END;
  ok := TRUE
END GetStringVal;

PROCEDURE (IN i: Item) PutStringVal*(IN s: ARRAY OF CHAR; OUT ok: BOOLEAN), NEW;
  VAR n,k: INTEGER; a: JL.Object;
BEGIN
  ok := FALSE;
  IF (i.vis <= readOnly) OR (i.typ # arrTyp) OR
     (Kind(Get(MKSTR("E."),Canon(i.q))) # charTyp) THEN RETURN END;
  n := LEN(s$); IF n >= i.Len() THEN RETURN END;
  a := i.Ref();
  FOR k := 0 TO n-1 DO JR.Array.setChar(a,k,s[k]) END;
  JR.Array.setChar(a,n,0X); ok := TRUE
END PutStringVal;

PROCEDURE (IN i: Item) BoolVal*(): BOOLEAN, NEW;
BEGIN
  IF i.field # NIL THEN RETURN i.field.getBoolean(i.owner) END;
  RETURN JR.Array.getBoolean(i.owner,i.index)
END BoolVal;
PROCEDURE (IN i: Item) PutBoolVal*(v: BOOLEAN), NEW;
BEGIN
  i.Writable;
  IF i.field # NIL THEN i.field.setBoolean(i.owner,v) ELSE JR.Array.setBoolean(i.owner,i.index,v) END
END PutBoolVal;

PROCEDURE (IN i: Item) CharVal*(): CHAR, NEW;
BEGIN
  IF i.field # NIL THEN RETURN i.field.getChar(i.owner) END;
  RETURN JR.Array.getChar(i.owner,i.index)
END CharVal;
PROCEDURE (IN i: Item) PutCharVal*(v: CHAR), NEW;
BEGIN
  i.Writable;
  IF i.field # NIL THEN i.field.setChar(i.owner,v) ELSE JR.Array.setChar(i.owner,i.index,v) END
END PutCharVal;

PROCEDURE (IN i: Item) IntVal*(): INTEGER, NEW;
BEGIN
  IF i.field # NIL THEN RETURN i.field.getInt(i.owner) END;
  RETURN JR.Array.getInt(i.owner,i.index)
END IntVal;
PROCEDURE (IN i: Item) PutIntVal*(v: INTEGER), NEW;
BEGIN
  i.Writable;
  IF i.typ = byteTyp THEN
    IF i.field # NIL THEN i.field.setByte(i.owner,SHORT(SHORT(v))) ELSE JR.Array.setByte(i.owner,i.index,SHORT(SHORT(v))) END; RETURN
  END;
  IF i.typ = sIntTyp THEN
    IF i.field # NIL THEN i.field.setShort(i.owner,SHORT(v)) ELSE JR.Array.setShort(i.owner,i.index,SHORT(v)) END; RETURN
  END;
  IF i.field # NIL THEN i.field.setInt(i.owner,v) ELSE JR.Array.setInt(i.owner,i.index,v) END
END PutIntVal;

PROCEDURE (IN i: Item) LongVal*(): LONGINT, NEW;
BEGIN
  IF i.field # NIL THEN RETURN i.field.getLong(i.owner) END;
  RETURN JR.Array.getLong(i.owner,i.index)
END LongVal;
PROCEDURE (IN i: Item) PutLongVal*(v: LONGINT), NEW;
BEGIN
  i.Writable;
  IF i.field # NIL THEN i.field.setLong(i.owner,v) ELSE JR.Array.setLong(i.owner,i.index,v) END
END PutLongVal;

PROCEDURE (IN i: Item) RealVal*(): REAL, NEW;
BEGIN
  IF i.field # NIL THEN RETURN i.field.getDouble(i.owner) END;
  RETURN JR.Array.getDouble(i.owner,i.index)
END RealVal;
PROCEDURE (IN i: Item) PutRealVal*(v: REAL), NEW;
BEGIN
  i.Writable;
  IF i.typ = sRealTyp THEN
    IF i.field # NIL THEN i.field.setFloat(i.owner,SHORT(v)) ELSE JR.Array.setFloat(i.owner,i.index,SHORT(v)) END; RETURN
  END;
  IF i.field # NIL THEN i.field.setDouble(i.owner,v) ELSE JR.Array.setDouble(i.owner,i.index,v) END
END PutRealVal;

PROCEDURE (IN i: Item) SetVal*(): SET, NEW;
VAR n,j: INTEGER; s: SET;
BEGIN
  n := i.IntVal(); s := {};
  FOR j := 0 TO 31 DO
    IF n MOD 2 = 1 THEN INCL(s,j) END;
    n := n DIV 2
  END;
  RETURN s
END SetVal;
PROCEDURE (IN i: Item) PutSetVal*(v: SET), NEW;
VAR n,j: INTEGER;
BEGIN
  n := 0;
  IF 31 IN v THEN n := -1 END;
  FOR j := 30 TO 0 BY -1 DO
    n := n*2; IF j IN v THEN INC(n) END
  END;
  i.PutIntVal(n)
END PutSetVal;

BEGIN
  props := JU.Properties.Init();
  props.load(JL.ClassLoader.getSystemResourceAsStream(MKSTR("bbmeta.properties")))
END Meta.
