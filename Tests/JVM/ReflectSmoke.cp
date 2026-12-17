MODULE ReflectSmoke;
IMPORT CPmain, Console, O3bbHostReflect, H := O3hostReflect;
TYPE
  Base* = POINTER TO EXTENSIBLE RECORD
    flags*: SET; locked-: INTEGER; hidden: INTEGER
  END;
  Child* = POINTER TO RECORD (Base)
    n*: INTEGER; b*: BOOLEAN; c*: CHAR; tiny*: BYTE; small*: SHORTINT;
    big*: LONGINT; r*: REAL; s*: SHORTREAL;
    name*: ARRAY 12 OF CHAR;
    inner*: RECORD value*: INTEGER END;
    grid*: ARRAY 2 OF ARRAY 3 OF INTEGER;
    ptr*: Base
  END;
VAR f: H.Factory; p: Child; o,a,e: H.Object; fields: H.ObjArr; any: ANYPTR;
    name: ARRAY 256 OF CHAR;
BEGIN
  f := O3bbHostReflect.New();
  any := f.New("ReflectSmoke.Child"); ASSERT(any IS Child); p := any(Child);
  o := f.ObjectGet(p); ASSERT(o # NIL); ASSERT(o.Type() = H.typRecord);
  o.TypeName(name); ASSERT(name = "ReflectSmoke.Child");
  fields := o.Fields(); ASSERT(fields # NIL); ASSERT(LEN(fields) = 14);
  ASSERT(o.Field("hidden") = NIL);
  ASSERT(o.Field("locked").ReadOnly());
  ASSERT(o.Field("flags").Type() = H.typSet);
  o.Field("flags").SetSet({0,5,31}); ASSERT(p.flags = {0,5,31});
  ASSERT(o.Field("flags").Set() = p.flags);
  o.Field("n").IntSet(42); ASSERT(p.n = 42);
  o.Field("b").BoolSet(TRUE); ASSERT(p.b);
  o.Field("c").CharSet("Z"); ASSERT(p.c = "Z");
  o.Field("tiny").IntSet(-7); ASSERT(p.tiny = -7);
  o.Field("small").IntSet(1234); ASSERT(p.small = 1234);
  o.Field("big").LongSet(1234567890123); ASSERT(p.big = 1234567890123);
  o.Field("r").RealSet(1.25); ASSERT(p.r = 1.25);
  o.Field("s").RealSet(2.5); ASSERT(p.s = 2.5);
  a := o.Field("name"); ASSERT(a.ArrayLen() = 12);
  ASSERT(a.StrSet("movie")); ASSERT(a.Str(name)); ASSERT(name = "movie");
  ASSERT(~a.StrSet("too long for array")); ASSERT(p.name = "movie");
  a := o.Field("inner"); ASSERT(a.Type() = H.typRecord);
  a.Field("value").IntSet(99); ASSERT(p.inner.value = 99);
  a := o.Field("grid"); e := a.ArrayElem(1).ArrayElem(2);
  e.IntSet(87); ASSERT(p.grid[1,2] = 87);
  a := o.Field("ptr"); ASSERT(a.Type() = H.typPointer);
  a.TypeName(name); ASSERT(name = "ReflectSmoke.Base");
  any := f.New(name); ASSERT(any IS Base); a.PtrSet(any);
  ASSERT(p.ptr = any(Base)); ASSERT(a.Ptr() = any);
  f.ClearFields(p); ASSERT(p.n = 0); ASSERT(p.flags = {}); ASSERT(p.ptr = NIL);
  ASSERT(p.grid[1,2] = 0); ASSERT(p.name = "");
  ASSERT(f.New("java.lang.String") = NIL); ASSERT(f.New("Missing.Type") = NIL);
  Console.WriteString("O3 JVM reflection OK"); Console.WriteLn
END ReflectSmoke.
