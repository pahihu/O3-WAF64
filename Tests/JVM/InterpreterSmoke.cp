MODULE InterpreterSmoke;
IMPORT CPmain, Console, Dialog, StdInterpreter, Meta, O3bbStartup, JL := java_lang, JIO := java_io;
TYPE Alias* = INTEGER;
VAR count*: INTEGER; flag: BOOLEAN; message: ARRAY 256 OF CHAR;
    b: BYTE; s: SHORTINT; l: LONGINT; r: REAL; f: SHORTREAL;

PROCEDURE Step*;
BEGIN INC(count) END Step;
PROCEDURE Add*(n: Alias);
BEGIN INC(count,n) END Add;
PROCEDURE Mixed*(n: BYTE; small: SHORTINT; big: LONGINT; real: REAL;
                 single: SHORTREAL; enabled: BOOLEAN; IN text: ARRAY OF CHAR);
BEGIN
  b := n; s := small; l := big; r := real; f := single; flag := enabled;
  message := text$
END Mixed;
PROCEDURE ValueText*(text: ARRAY OF CHAR);
BEGIN message := text$; text[0] := "X" END ValueText;
PROCEDURE Bool*(enabled: BOOLEAN);
BEGIN flag := enabled END Bool;
PROCEDURE Private;
BEGIN count := -999 END Private;
PROCEDURE Returns*(): INTEGER;
BEGIN RETURN 1 END Returns;
PROCEDURE Mutate*(VAR n: INTEGER);
BEGIN n := 0 END Mutate;
PROCEDURE Output*(OUT n: INTEGER);
BEGIN n := 0 END Output;
PROCEDURE CharArg*(c: CHAR);
BEGIN count := ORD(c) END CharArg;
PROCEDURE SetArg*(s: SET);
BEGIN count := 0 END SetArg;
PROCEDURE Trap*;
BEGIN THROW("command trap") END Trap;

PROCEDURE Check(IN cmd: ARRAY OF CHAR; expected: INTEGER);
  VAR res: INTEGER;
BEGIN
  Dialog.Call(cmd,"",res);
  IF res # expected THEN
    Console.WriteString(cmd); Console.WriteString(" returned "); Console.WriteInt(res,0);
    Console.WriteString(" expected "); Console.WriteInt(expected,0); Console.WriteLn
  END;
  ASSERT(res = expected)
END Check;

PROCEDURE CheckTrap(): BOOLEAN;
  VAR res: INTEGER;
BEGIN
  Dialog.Call("InterpreterSmoke.Trap","",res); RETURN FALSE
RESCUE (x)
  RETURN x.getMessage().equals(MKSTR("command trap"))
END CheckTrap;

PROCEDURE Config;
  VAR w: JIO.FileWriter; file: JIO.File; ok: BOOLEAN; path: ARRAY 1024 OF CHAR;
BEGIN
  file := JIO.File.createTempFile(MKSTR("waf-command"),MKSTR(".txt"));
  w := JIO.FileWriter.Init(file);
  w.write(MKSTR("InterpreterSmoke.count 10")); w.write(10);
  w.write(MKSTR("InterpreterSmoke.Add(3);InterpreterSmoke.Step")); w.write(10);
  w.write(MKSTR( !"\"InterpreterSmoke.ValueText('with spaces')\"" )); w.write(10);
  w.close();
  Meta.Copy(file.getAbsolutePath(),path); O3bbStartup.Config(path);
  ok := file.delete();
  ASSERT((count = 14) & (message = "with spaces"))
END Config;

BEGIN
  O3bbStartup.InitHosts;
  Check("InterpreterSmoke.Step; InterpreterSmoke.Step()",0);
  Check(" InterpreterSmoke . Add ( +40 ) ; InterpreterSmoke.Add(-2) ",0);
  Check("InterpreterSmoke.Add(0FFFFFFFFH);InterpreterSmoke.Add(101%2)",0);
  ASSERT(count = 44);
  Check("InterpreterSmoke.Mixed(-128,32767,0FFFFFFFFH,1.25,2.5,TRUE,'a;b,c')",0);
  ASSERT((b = -128) & (s = 32767) & (l = -1) & (r = 1.25) & (f = 2.5) & flag);
  ASSERT(message = "a;b,c");
  Check("InterpreterSmoke.ValueText(`backtick`)",0); ASSERT(message = "backtick");
  Check('InterpreterSmoke.ValueText("árvíz")',0); ASSERT(message = "árvíz");
  Check("InterpreterSmoke.ValueText('')",0); ASSERT(message = "");
  Check("InterpreterSmoke.Bool(FALSE)",0); ASSERT(~flag);
  Check("Missing.Step",1); Check("InterpreterSmoke.Private",7);
  Check("InterpreterSmoke.Returns()",26); Check("InterpreterSmoke.Mutate(1)",26);
  Check("InterpreterSmoke.Output(1)",26); Check("InterpreterSmoke.SetArg(1)",26);
  Check("InterpreterSmoke.CharArg(65)",26); Check("InterpreterSmoke.Add()",26);
  Check("InterpreterSmoke.Add(TRUE)",26); Check("InterpreterSmoke.Add(1,2)",26);
  Check("InterpreterSmoke.Add(2147483648)",16);
  Check("InterpreterSmoke.Add(100000000H)",16);
  Check("InterpreterSmoke.Add(1,)",16);
  Check("InterpreterSmoke.Add(1",18); Check("InterpreterSmoke.ValueText('no end)",20);
  Check("InterpreterSmoke.Mixed(128,0,0,0,0,FALSE,'')",26);
  Check("InterpreterSmoke.Mixed(0,32768,0,0,0,FALSE,'')",26);
  Check("InterpreterSmoke.Mixed(0,0,0,0,0.1,FALSE,'')",26);
  Check("InterpreterSmoke.Mixed(0,0,0,0,16777217,FALSE,'')",26);
  Check("InterpreterSmoke.Step;Missing.Step;InterpreterSmoke.Step",1);
  ASSERT(count = 45);
  Check("InterpreterSmoke.Step invalid",16); ASSERT(count = 45);
  ASSERT(CheckTrap()); Config;
  Console.WriteString("O3 JVM BlackBox command interpreter OK"); Console.WriteLn
END InterpreterSmoke.
