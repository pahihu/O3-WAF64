MODULE StdInterpreter;
(* Headless port of BlackBox StdInterpreter (Oberon microsystems,
   A. Dmitriev, K8; BSD-2-Clause, see BBCP-LICENSE.txt).
   No Views deposit queue, GUI localization or native loader. *)
IMPORT Dialog, Meta, JL := java_lang;
CONST
  modNotFound*=1; procNotFound*=7; identExpected*=12; unknownIdent*=13;
  syntaxError*=16; rparenExpected*=18; quoteExpected*=20;
  incompParList*=26; stringTooLong*=27;
TYPE
  Hook = POINTER TO RECORD (Dialog.CallHook) END;
  Parser = RECORD
    text: JL.String;
    pos, res: INTEGER;
    ch: CHAR
  END;

PROCEDURE Next(VAR p: Parser);
BEGIN
  IF p.pos < p.text.length() THEN
    p.ch := p.text.charAt(p.pos); INC(p.pos)
  ELSE p.ch := 0X
  END
END Next;

PROCEDURE Spaces(VAR p: Parser);
BEGIN WHILE (p.ch # 0X) & (p.ch <= " ") DO Next(p) END END Spaces;

PROCEDURE Letter(ch: CHAR): BOOLEAN;
BEGIN RETURN (ch >= "A") & (ch <= "Z") OR (ch >= "a") & (ch <= "z") OR (ch = "_") END Letter;
PROCEDURE Digit(ch: CHAR): BOOLEAN;
BEGIN RETURN (ch >= "0") & (ch <= "9") END Digit;
PROCEDURE Hex(ch: CHAR): BOOLEAN;
BEGIN RETURN Digit(ch) OR (ch >= "A") & (ch <= "F") END Hex;

PROCEDURE Ident(VAR p: Parser; OUT name: Meta.Name);
  VAR i: INTEGER;
BEGIN
  i := 0; name := "";
  IF ~Letter(p.ch) THEN p.res := identExpected; RETURN END;
  WHILE Letter(p.ch) OR Digit(p.ch) DO
    IF i = LEN(name)-1 THEN p.res := syntaxError; RETURN END;
    name[i] := p.ch; INC(i); Next(p)
  END;
  name[i] := 0X; Spaces(p)
END Ident;

PROCEDURE Number(s: JL.String; OUT arg: JL.Object): BOOLEAN;
  VAR n: LONGINT; i,base: INTEGER; r: REAL;
BEGIN
  arg := NIL;
  IF s.matches(MKSTR("[0-9][0-9A-F]*H")) THEN
    n := JL.Long.parseLong(s.substring(0,s.length()-1),16);
    IF n > 4294967295 THEN RETURN FALSE END;
    IF n > MAX(INTEGER) THEN n := n-4294967296 END;
    arg := JL.Integer.valueOf(SHORT(n))
  ELSIF s.matches(MKSTR("[+-]?[0-9A-F]+%[0-9]+")) THEN
    i := s.indexOf(ORD("%")); base := JL.Integer.parseInt(s.substring(i+1));
    IF (base < 2) OR (base > 16) THEN RETURN FALSE END;
    arg := JL.Integer.valueOf(JL.Integer.parseInt(s.substring(0,i),base))
  ELSIF s.matches(MKSTR("[+-]?[0-9]+")) THEN
    arg := JL.Integer.valueOf(JL.Integer.parseInt(s))
  ELSIF s.matches(MKSTR("[+-]?[0-9]*[.][0-9]*")) THEN
    r := JL.Double.parseDouble(s);
    IF JL.Double.isInfinite(r) OR JL.Double.isNaN(r) THEN RETURN FALSE END;
    arg := JL.Double.valueOf(r)
  ELSE RETURN FALSE
  END;
  RETURN TRUE
RESCUE (x)
  arg := NIL;
  RETURN FALSE
END Number;

PROCEDURE Parameter(VAR p: Parser; OUT arg: JL.Object);
  VAR q: CHAR; start,n: INTEGER; name: Meta.Name;
BEGIN
  arg := NIL;
  IF (p.ch = "'") OR (p.ch = '"') OR (p.ch = "`") THEN
    q := p.ch; start := p.pos; Next(p); n := 0;
    WHILE (p.ch # 0X) & (p.ch # q) DO INC(n); Next(p) END;
    IF n >= LEN(name)-1 THEN p.res := stringTooLong
    ELSIF p.ch # q THEN p.res := quoteExpected
    ELSE arg := p.text.substring(start,start+n); Next(p); Spaces(p)
    END
  ELSIF Digit(p.ch) OR (p.ch = "+") OR (p.ch = "-") THEN
    start := p.pos-1; n := 1; Next(p);
    WHILE Hex(p.ch) DO INC(n); Next(p) END;
    IF p.ch = "H" THEN INC(n); Next(p)
    ELSIF (p.ch = ".") OR (p.ch = "%") THEN
      INC(n); Next(p); WHILE Digit(p.ch) DO INC(n); Next(p) END
    END;
    IF ~Number(p.text.substring(start,start+n),arg) THEN p.res := syntaxError END;
    Spaces(p)
  ELSIF Letter(p.ch) THEN
    Ident(p,name);
    IF p.res = 0 THEN
      IF name = "TRUE" THEN arg := JL.Boolean.valueOf(TRUE)
      ELSIF name = "FALSE" THEN arg := JL.Boolean.valueOf(FALSE)
      ELSE p.res := syntaxError
      END
    END
  ELSE p.res := syntaxError
  END
END Parameter;

PROCEDURE Command(VAR p: Parser);
  VAR module,proc: Meta.Name; args: Meta.Arguments; count: INTEGER;
BEGIN
  Ident(p,module); IF p.res # 0 THEN RETURN END;
  IF p.ch # "." THEN p.res := unknownIdent; RETURN END;
  Next(p); Spaces(p); Ident(p,proc); IF p.res # 0 THEN RETURN END;
  NEW(args,100); count := 0;
  IF p.ch = "(" THEN
    Next(p); Spaces(p);
    IF p.ch # ")" THEN
      LOOP
        IF count = LEN(args) THEN p.res := incompParList; RETURN END;
        Parameter(p,args[count]); IF p.res # 0 THEN RETURN END;
        INC(count);
        IF p.ch # "," THEN EXIT END;
        Next(p); Spaces(p)
      END
    END;
    IF p.ch # ")" THEN p.res := rparenExpected; RETURN END;
    Next(p); Spaces(p)
  END;
  IF (p.ch # 0X) & (p.ch # ";") THEN p.res := syntaxError; RETURN END;
  p.res := Meta.Invoke(module,proc,args,count)
END Command;

PROCEDURE Execute*(IN command: ARRAY OF CHAR; OUT res: INTEGER);
  VAR p: Parser;
BEGIN
  p.text := MKSTR(command$); p.pos := 0; p.res := 0; Next(p); Spaces(p);
  IF ~Letter(p.ch) THEN res := syntaxError; RETURN END;
  Command(p);
  WHILE (p.res = 0) & (p.ch = ";") DO
    Next(p); Spaces(p); Command(p)
  END;
  res := p.res
END Execute;

PROCEDURE (h: Hook) Call(IN proc, errorMsg: ARRAY OF CHAR; VAR res: INTEGER);
  VAR detail: JL.String;
BEGIN
  Execute(proc,res);
  IF (res # 0) & (errorMsg # "") THEN
    CASE res OF
    | modNotFound: detail := MKSTR("module not found")
    | procNotFound: detail := MKSTR("exported command not found")
    | identExpected: detail := MKSTR("identifier expected")
    | unknownIdent: detail := MKSTR("qualified identifier expected")
    | rparenExpected: detail := MKSTR("right parenthesis expected")
    | quoteExpected: detail := MKSTR("closing quote expected")
    | incompParList: detail := MKSTR("incompatible parameter list")
    | stringTooLong: detail := MKSTR("string too long")
    ELSE detail := MKSTR("syntax error")
    END;
    JL.System.err.println(MKSTR(errorMsg$).concat(MKSTR(": ")).concat(detail))
  END
END Call;

PROCEDURE Install*;
  VAR h: Hook;
BEGIN IF Dialog.callHook = NIL THEN NEW(h); Dialog.SetCallHook(h) END END Install;

BEGIN Install
END StdInterpreter.
