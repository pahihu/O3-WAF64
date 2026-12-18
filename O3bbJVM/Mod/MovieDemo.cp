MODULE O3bbMovieDemo;
IMPORT CPmain, ProgArgs, Console, JL := java_lang, AppStartup,
  O3bbStartup, O3bbWebServer, Strings := O3baseStrings;

TYPE ShutdownHook = POINTER TO RECORD (JL.Thread)
  serverThread: JL.Thread
END;

PROCEDURE (hook: ShutdownHook) run*;
BEGIN
  hook.serverThread.interrupt();
  hook.serverThread.join()
END run;

PROCEDURE Main;
  VAR arg: ARRAY 32 OF CHAR; seconds: INTEGER; hook: ShutdownHook;
BEGIN
  seconds := 0;
  ASSERT(ProgArgs.ArgNumber() <= 1,20);
  IF ProgArgs.ArgNumber() = 1 THEN
    ProgArgs.GetArg(0,arg);
    ASSERT(Strings.IntValid(arg),20);
    seconds := JL.Integer.parseInt(MKSTR(arg$));
    ASSERT(seconds >= 0,20)
  END;
  NEW(hook); hook.serverThread := JL.Thread.currentThread();
  JL.Runtime.getRuntime().addShutdownHook(hook);
  O3bbStartup.ConfigStd;
  ASSERT(O3bbWebServer.action # NIL,100);
  Console.WriteString("O3 JVM movie application ready on ");
  Console.WriteInt(O3bbWebServer.port,0); Console.WriteLn;
  AppStartup.Run(seconds);
  Console.WriteString("O3 JVM movie application stopped"); Console.WriteLn;
RESCUE (x)
  AppStartup.Stop; THROW(x)
END Main;

BEGIN
  Main
END O3bbMovieDemo.
