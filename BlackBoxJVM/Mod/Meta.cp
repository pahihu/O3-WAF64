MODULE Meta;
(* Headless reflection using exported GPCP symbol metadata.
   No access to private Java members or arbitrary class construction. *)
IMPORT JL := java_lang, JR := java_lang_reflect, JU := java_util, JIO := java_io;
CONST
  boolTyp*=1; sCharTyp*=2; charTyp*=3; byteTyp*=4; sIntTyp*=5; intTyp*=6;
  longTyp*=7; sRealTyp*=8; realTyp*=9; setTyp*=10; arrTyp*=11; recTyp*=12;
  ptrTyp*=13; anyRecTyp*=14; anyPtrTyp*=15;
  hidden*=0; readOnly*=1; exported*=2;
  varObj*=1; fieldObj*=2; typObj*=3; procObj*=4;
TYPE
  Name* = ARRAY 256 OF CHAR;
  Item* = RECORD
    typ*, vis*, obj*: INTEGER;
    owner: JL.Object;
    field: JR.Field;
    command: JR.Method;
    index: INTEGER;
    q: JL.String
  END;
  Names* = POINTER TO ARRAY OF JL.String;
  Arguments* = POINTER TO ARRAY OF JL.Object;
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
BEGIN RETURN i.obj # 0 END Valid;

PROCEDURE (IN i: Item) Ref(): JL.Object, NEW;
BEGIN
  IF i.field # NIL THEN RETURN i.field.get(i.owner) END;
  IF i.index >= 0 THEN RETURN JR.Array.get(i.owner,i.index) END;
  RETURN i.owner
END Ref;

PROCEDURE GetItem*(obj: ANYPTR; OUT i: Item);
BEGIN
  i.typ := 0; i.obj := 0; i.owner := NIL; i.field := NIL; i.index := -1; i.vis := exported;
  IF obj = NIL THEN RETURN END; i.owner := obj(JL.Object);
  i.q := Get(MKSTR("J."),i.owner.getClass().getName());
  IF i.q # NIL THEN i.typ := recTyp; i.obj := varObj END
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
  e.typ := 0; e.obj := 0;
  IF (idx < 0) OR (idx >= i.Len()) THEN RETURN END;
  e.owner := i.Ref(); e.field := NIL; e.index := idx; e.vis := i.vis;
  e.q := Get(MKSTR("E."),Canon(i.q)); e.typ := Kind(e.q);
  IF e.typ # 0 THEN e.obj := fieldObj END
END Index;

PROCEDURE (IN i: Item) Lookup*(IN name: ARRAY OF CHAR; OUT f: Item), NEW;
  VAR q,k,t: JL.String;
BEGIN
  f.typ := 0; f.obj := 0;
  IF i.typ # recTyp THEN RETURN END;
  q := Canon(i.q);
  WHILE q # NIL DO
    k := q.concat(MKSTR(".")).concat(MKSTR(name$));
    t := Get(MKSTR("F."),k);
    IF t # NIL THEN
      f.owner := i.Ref(); f.field := f.owner.getClass().getField(MKSTR(name$));
      f.index := -1; f.q := t; f.typ := Kind(t); f.vis := i.vis;
      IF Get(MKSTR("V."),k) # NIL THEN f.vis := readOnly END;
      IF f.typ # 0 THEN f.obj := fieldObj END;
      RETURN
    END;
    q := Canon(Get(MKSTR("B."),q))
  END
RESCUE (x)
  f.typ := 0; f.obj := 0
END Lookup;

PROCEDURE ModuleClass(module: JL.String): JL.Class;
BEGIN
  RETURN JL.Class.forName(MKSTR("CP.").concat(module).concat(MKSTR(".")).concat(module))
END ModuleClass;

PROCEDURE Global(q: JL.String; dot: INTEGER; OUT item: Item);
  VAR t, name: JL.String; c: JL.Class; params: POINTER TO ARRAY OF JL.Class;
BEGIN
  item.obj := 0; item.typ := 0; item.vis := exported; item.index := -1;
  item.owner := NIL; item.field := NIL; item.command := NIL;
  t := Get(MKSTR("G."),q);
  IF t # NIL THEN
    c := ModuleClass(q.substring(0,dot)); name := q.substring(dot+1);
    item.field := c.getField(name); item.q := t; item.typ := Kind(t);
    IF Get(MKSTR("V."),q) # NIL THEN item.vis := readOnly END;
    IF item.typ # 0 THEN item.obj := varObj END
  ELSIF Get(MKSTR("C."),q) # NIL THEN
    c := ModuleClass(q.substring(0,dot));
    params := NIL; item.command := c.getMethod(q.substring(dot+1),params);
    item.obj := procObj
  ELSE
    item.q := q; item.typ := Kind(q);
    IF item.typ # 0 THEN item.obj := typObj END
  END
RESCUE (x)
  item.obj := 0; item.typ := 0
END Global;

PROCEDURE Dereference(IN i: Item; OUT target: Item);
  VAR value: JL.Object;
BEGIN
  target.obj := 0; target.typ := 0;
  target.field := NIL;
  IF (i.typ # ptrTyp) OR (i.obj = typObj) THEN RETURN END;
  value := i.Ref();
  IF value = NIL THEN RETURN END;
  target.owner := value; target.index := -1; target.vis := exported;
  target.q := Get(MKSTR("E."),Canon(i.q));
  target.typ := Kind(target.q);
  IF Get(MKSTR("R."),Canon(i.q)) # NIL THEN
    target.q := i.q; target.typ := recTyp
  END;
  IF target.typ # 0 THEN target.obj := varObj END
END Dereference;

PROCEDURE LookupPath*(IN path: ARRAY OF CHAR; OUT item: Item);
  VAR p, dot, start, idx, digit: INTEGER; q: JL.String;
      current, next: Item; name: Name;
BEGIN
  item.obj := 0; item.typ := 0;
  dot := 0;
  WHILE (path[dot] # 0X) & (path[dot] # ".") DO INC(dot) END;
  IF (dot = 0) OR (path[dot] = 0X) THEN RETURN END;
  p := dot+1;
  WHILE (path[p] # 0X) & (path[p] # ".") & (path[p] # "[") DO INC(p) END;
  q := MKSTR(path$);
  Global(q.substring(0,p),dot,current);
  WHILE current.Valid() & (path[p] # 0X) DO
    IF current.obj IN {typObj,procObj} THEN RETURN END;
    IF current.typ = ptrTyp THEN
      Dereference(current,next); current := next;
      IF ~current.Valid() THEN RETURN END
    END;
    IF path[p] = "." THEN
      INC(p); start := p;
      WHILE (path[p] # 0X) & (path[p] # ".") & (path[p] # "[") DO INC(p) END;
      IF (p = start) OR (p-start >= LEN(name)) THEN RETURN END;
      Copy(q.substring(start,p),name);
      current.Lookup(name,next)
    ELSIF path[p] = "[" THEN
      INC(p); start := p; idx := 0;
      WHILE (path[p] >= "0") & (path[p] <= "9") DO
        digit := ORD(path[p])-ORD("0");
        IF idx > (MAX(INTEGER)-digit) DIV 10 THEN RETURN END;
        idx := idx*10+digit; INC(p)
      END;
      IF (p = start) OR (path[p] # "]") THEN RETURN END;
      INC(p); current.Index(idx,next)
    ELSE RETURN
    END;
    current := next
  END;
  item := current
END LookupPath;

PROCEDURE (IN i: Item) Call*(): BOOLEAN, NEW;
  VAR ignored: JL.Object; args: POINTER TO ARRAY OF JL.Object;
BEGIN
  IF i.obj # procObj THEN RETURN FALSE END;
  args := NIL; ignored := i.command.invoke(NIL,args);
  RETURN TRUE
END Call;

(* The command interpreter gets its formal types from CP symbols, not
   JVM method visibility or erased parameter types. *)
PROCEDURE Convert(arg: JL.Object; formal: JL.String; OUT value: JL.Object;
                  OUT javaType: JL.String): BOOLEAN;
  VAR k,n,i: INTEGER; r: REAL; f: SHORTREAL; str: JL.String; chars: POINTER TO ARRAY OF CHAR;
BEGIN
  value := NIL; javaType := NIL;
  IF formal.equals(MKSTR("CHAR_ARRAY")) THEN
    javaType := MKSTR("[C");
    IF arg IS JL.String THEN
      str := arg(JL.String); NEW(chars,str.length()+1);
      FOR i := 0 TO str.length()-1 DO chars[i] := str.charAt(i) END;
      value := chars;
      RETURN TRUE
    END;
    RETURN FALSE
  END;
  k := Kind(formal);
  IF (k = boolTyp) & (arg IS JL.Boolean) THEN
    javaType := MKSTR("boolean"); value := arg; RETURN TRUE
  END;
  IF arg IS JL.Integer THEN
    n := arg(JL.Integer).intValue();
    CASE k OF
    | byteTyp:
      IF (n < MIN(BYTE)) OR (n > MAX(BYTE)) THEN RETURN FALSE END;
      javaType := MKSTR("byte"); value := JL.Byte.valueOf(SHORT(SHORT(n)))
    | sIntTyp:
      IF (n < MIN(SHORTINT)) OR (n > MAX(SHORTINT)) THEN RETURN FALSE END;
      javaType := MKSTR("short"); value := JL.Short.valueOf(SHORT(n))
    | intTyp: javaType := MKSTR("int"); value := arg
    | longTyp: javaType := MKSTR("long"); value := JL.Long.valueOf(LONG(n))
    | realTyp: javaType := MKSTR("double"); value := JL.Double.valueOf(n)
    | sRealTyp:
      r := n; f := SHORT(r);
      IF LONG(f) # r THEN RETURN FALSE END;
      javaType := MKSTR("float"); value := JL.Float.valueOf(f)
    ELSE RETURN FALSE
    END;
    RETURN TRUE
  END;
  IF arg IS JL.Double THEN
    r := arg(JL.Double).doubleValue();
    IF k = realTyp THEN javaType := MKSTR("double"); value := arg; RETURN TRUE END;
    IF k = sRealTyp THEN
      f := SHORT(r);
      IF LONG(f) # r THEN RETURN FALSE END;
      javaType := MKSTR("float"); value := JL.Float.valueOf(f); RETURN TRUE
    END
  END;
  RETURN FALSE
END Convert;

PROCEDURE Invoke*(IN module, proc: ARRAY OF CHAR; args: Arguments; count: INTEGER): INTEGER;
  VAR m,p,s: JL.String; formal, types: Names; values: Arguments;
      methods: POINTER TO ARRAY OF JR.Method; params: POINTER TO ARRAY OF JL.Class;
      c: JL.Class; method: JR.Method; i,j: INTEGER; ok: BOOLEAN; ignored: JL.Object;
BEGIN
  m := MKSTR(module$); p := MKSTR(proc$);
  IF Get(MKSTR("M."),m) = NIL THEN RETURN 1 END;
  s := Get(MKSTR("P."),m.concat(MKSTR(".")).concat(p));
  IF s = NIL THEN RETURN 7 END;
  IF s.equals(MKSTR("!")) THEN RETURN 26 END;
  IF (count < 0) OR (count > LEN(args)) THEN RETURN 26 END;
  formal := NIL;
  IF s.length() = 0 THEN
    IF count # 0 THEN RETURN 26 END
  ELSE
    formal := s.split(MKSTR(","));
    IF LEN(formal) # count THEN RETURN 26 END
  END;
  NEW(types,count); NEW(values,count);
  FOR i := 0 TO count-1 DO
    IF ~Convert(args[i],formal[i],values[i],types[i]) THEN RETURN 26 END
  END;
  c := ModuleClass(m); methods := c.getMethods();
  FOR i := 0 TO LEN(methods)-1 DO
    method := methods[i];
    IF method.getName().equals(p) & JR.Modifier.isStatic(method.getModifiers()) &
        method.getReturnType().getName().equals(MKSTR("void")) THEN
      params := method.getParameterTypes();
      IF LEN(params) = count THEN
        ok := TRUE;
        FOR j := 0 TO count-1 DO
          IF ~params[j].getName().equals(types[j]) THEN ok := FALSE END
        END;
        IF ok THEN
          ignored := method.invoke(NIL,values); RETURN 0
        END
      END
    END
  END;
  RETURN 26
RESCUE (x)
  (* A trap in the invoked CP command is not a syntax/type error. *)
  IF x IS JR.InvocationTargetException THEN
    IF x(JR.InvocationTargetException).getCause() IS JL.Exception THEN
      THROW(x(JR.InvocationTargetException).getCause()(JL.Exception))
    END
  END;
  THROW(x)
END Invoke;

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
