MODULE AnyPtrSmoke;
  IMPORT CPmain, Console;
  TYPE P = POINTER TO RECORD n: INTEGER END;
  VAR keys: SET; data: ANYPTR;
  PROCEDURE Get(OUT k: SET; OUT d: ANYPTR): BOOLEAN;
    VAR p: P;
  BEGIN
    NEW(p); p.n := 42; d := p; k := {1,3}; RETURN TRUE
  END Get;
  PROCEDURE Clear(VAR d: ANYPTR);
  BEGIN d := NIL END Clear;
  PROCEDURE Branch(flag: BOOLEAN): INTEGER;
    VAR obj: ANYPTR; p: P;
  BEGIN
    NEW(p); p.n := 17; obj := p;
    IF flag THEN RETURN obj(P).n ELSE RETURN 0 END
  END Branch;
BEGIN
  ASSERT(Branch(TRUE) = 17); ASSERT(Branch(FALSE) = 0);
  ASSERT(Get(keys,data)); ASSERT(keys = {1,3});
  ASSERT(data IS P); ASSERT(data(P).n = 42);
  Clear(data); ASSERT(data = NIL);
  Console.WriteString("GPCP ANYPTR boxing OK"); Console.WriteLn
END AnyPtrSmoke.
