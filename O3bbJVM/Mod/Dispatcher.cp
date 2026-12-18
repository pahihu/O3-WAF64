MODULE O3bbDispatcher;
IMPORT CPmain, ProgArgs, Console, JL := java_lang, O3bbStartup,
  D := O3bbWebDispatcher, O3stdWebDispatcher, S := O3baseStrings;

TYPE ShutdownHook = POINTER TO RECORD (JL.Thread)
  thread: JL.Thread
END;

PROCEDURE (hook: ShutdownHook) run*;
BEGIN hook.thread.interrupt(); hook.thread.join() END run;

PROCEDURE Port(index: INTEGER): INTEGER;
  VAR arg: ARRAY 32 OF CHAR; p: INTEGER;
BEGIN
  ProgArgs.GetArg(index,arg);
  ASSERT(S.IntValid(arg),20); p := JL.Integer.parseInt(MKSTR(arg$));
  ASSERT((p > 0) & (p <= 65535),20);
  RETURN p
END Port;

PROCEDURE Main;
  VAR count,i,p: INTEGER; host: ARRAY 256 OF CHAR; hook: ShutdownHook;
BEGIN
  count := ProgArgs.ArgNumber();
  IF (count < 3) OR (count MOD 2 = 0) THEN
    Console.WriteString("Usage: O3bbDispatcher listen-port backend-host backend-port [backend-host backend-port ...]");
    Console.WriteLn; JL.System.exit(2); RETURN
  END;
  O3bbStartup.InitHosts;
  D.ActionStart("127.0.0.1",Port(0),FALSE); ASSERT(D.action # NIL,100);
  i := 1;
  WHILE i < count DO
    ProgArgs.GetArg(i,host); p := Port(i+1);
    D.action.d.AddServer(host,p); INC(i,2)
  END;
  NEW(hook); hook.thread := JL.Thread.currentThread();
  JL.Runtime.getRuntime().addShutdownHook(hook);
  Console.WriteString("O3 JVM dispatcher ready on "); Console.WriteInt(D.port,0); Console.WriteLn;
  WHILE D.action # NIL DO O3bbStartup.Cycle; JL.Thread.sleep(D.action.cycle) END;
  O3bbStartup.Shutdown;
RESCUE (x)
  O3bbStartup.Shutdown;
  IF ~(x IS JL.InterruptedException) THEN THROW(x) END
END Main;

BEGIN Main
END O3bbDispatcher.
