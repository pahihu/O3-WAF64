MODULE ServerSmoke;
  IMPORT CPmain, Console, ProgArgs, JL := java_lang,
    O3baseTypes, O3baseWebUtil, O3bbWebServer, O3bbStartup, O3stdWebUtil,
    HFiles := O3hostFiles, O3bbHostFiles, H := O3hostNet, J := O3bbHostNet, Util := O3hostUtil, O3bbHostUtil,
    S := O3stdWebServer, Ws := O3baseWebServlets, Wh := O3baseWebHttp,
    Files := O3baseFiles, Map := O3baseMappers, Str := O3baseStrings;
  TYPE Demo = POINTER TO RECORD (Ws.Servlet) END;
       Counter = POINTER TO RECORD n: INTEGER END;
  VAR server: S.Server; demo: Demo; arg: ARRAY 32 OF CHAR;
      port: INTEGER; stopAt, deadline: LONGINT;
  PROCEDURE (d: Demo) Do(m: Ws.Msg);
    VAR file: Files.File; fmt: Map.Formatter; value: Wh.QVal; any: ANYPTR; count: Counter;
  BEGIN
    IF m.param[1]$ = "static" THEN
      m.Respond(O3stdWebUtil.ResponseFile("server-static.txt")); RETURN
    END;
    any := NIL; count := NIL; value := NIL; file := Files.memFactory.Temp(); fmt := Map.FormatterNew(file.WrNew());
    IF m.param[1]$ = "stop" THEN
      fmt.Str("stopping"); stopAt := Util.clock.Ticks() + 200
    ELSE
      any := m.session.Get("counter");
      IF any = NIL THEN NEW(count); m.session.Set("counter",count)
      ELSE count := any(Counter) END;
      INC(count.n);
      fmt.Str("session="); fmt.Int(m.session.id); fmt.Str(";count="); fmt.Int(count.n);
      IF m.query # NIL THEN
        value := m.query.Get("q");
        IF value # NIL THEN fmt.Str(";q="); fmt.Str(value.sp) END
      END
    END;
    m.Respond(Wh.ResponseUtf8Html(file))
  END Do;
BEGIN
  ASSERT(ProgArgs.ArgNumber() = 1);
  ProgArgs.GetArg(0,arg); port := Str.Int(arg);
  ASSERT((port > 0) & (port < 65536));
  O3bbStartup.InitHosts; O3bbStartup.InitHosts; ASSERT(O3bbStartup.initialized);
  O3bbWebServer.ActionStart("127.0.0.1",port,port); ASSERT(O3bbWebServer.action # NIL);
  server := O3bbWebServer.action.s; server.log := TRUE;
  NEW(demo); demo.QualidentSet("demo"); server.ServletRegister(demo);
  Console.WriteString("O3 JVM HTTP ready"); Console.WriteLn;
  deadline := Util.clock.Ticks() + 15000;
  WHILE (Util.clock.Ticks() < deadline) & ((stopAt = 0) OR (Util.clock.Ticks() < stopAt)) DO
    O3bbWebServer.Cycle; JL.Thread.sleep(O3bbWebServer.action.cycle)
  END;
  O3bbStartup.Shutdown; O3bbStartup.Shutdown; ASSERT(O3bbWebServer.action = NIL);
  ASSERT(stopAt # 0);
  Console.WriteString("O3 JVM HTTP shutdown OK"); Console.WriteLn
END ServerSmoke.
