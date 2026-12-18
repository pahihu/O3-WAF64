MODULE DispatchSmoke;
IMPORT CPmain, Console, ProgArgs, JL := java_lang, O3bbStartup, O3bbWebClient,
  D := O3bbWebDispatcher, O3stdWebDispatcher, S := O3stdWebServer,
  Ws := O3baseWebServlets, Wh := O3baseWebHttp, F := O3baseFiles,
  Map := O3baseMappers, T := O3baseTypes, Str := O3baseStrings,
  HUtil := O3hostUtil, O3bbHostUtil, O3baseMath;

TYPE
  Backend = POINTER TO RECORD (Ws.Servlet)
    label: ARRAY 8 OF CHAR
  END;
  Callback = POINTER TO RECORD (O3bbWebClient.Client)
    mode: INTEGER
  END;
VAR a,b: S.Server; front,raw,first,second: INTEGER; done: INTEGER; stopAt: LONGINT;

PROCEDURE (c: Callback) Do(r: Wh.Response);
  VAR reader: F.Reader; text: ARRAY 32 OF CHAR; ch: CHAR; i: INTEGER;
BEGIN
  ASSERT(r.statusCode = Wh.sOk);
  IF c.mode = 1 THEN
    ASSERT(r.body # NIL); reader := r.body.RdNew(); i := 0;
    LOOP
      reader.Char(ch);
      IF reader.end THEN EXIT END;
      text[i] := ch; INC(i)
    END;
    text[i] := 0X; ASSERT(text = "whole reply")
  ELSIF c.mode = 2 THEN
    ASSERT((r.body = NIL) & (r.contentLength = 1))
  ELSE HALT(100)
  END;
  INC(done)
END Do;

PROCEDURE (c: Callback) Error(error: INTEGER);
BEGIN
  CASE c.mode OF
    3: ASSERT(error = O3bbWebClient.timeout)
  | 4: ASSERT(error = O3bbWebClient.notConnected)
  | 5: ASSERT(error = O3bbWebClient.noStream)
  | 6: ASSERT(error = O3bbWebClient.badResponse)
  ELSE HALT(101)
  END;
  INC(done)
END Error;

PROCEDURE ClientRequest(mode: INTEGER; IN method,path: ARRAY OF CHAR; port: INTEGER);
  VAR rq: Wh.Request; c: Callback; number: ARRAY 32 OF CHAR;
BEGIN
  NEW(rq); rq.SetDefault; rq.method := method$; T.SpSet(rq.uri,path);
  Str.IntToStr(port,number); rq.host := "127.0.0.1:" + number$;
  NEW(c); c.mode := mode;
  IF mode = 3 THEN O3bbWebClient.Send(rq,c,1)
  ELSE O3bbWebClient.Send(rq,c,4)
  END
END ClientRequest;

PROCEDURE (s: Backend) Do(m: Ws.Msg);
  VAR file: F.File; fmt: Map.Formatter; i: INTEGER;
BEGIN
  file := F.memFactory.Temp(); fmt := Map.FormatterNew(file.WrNew());
  IF m.param[1]$ = "enable" THEN
    D.action.d.AddServer("127.0.0.1",first);
    D.action.d.AddServer("127.0.0.1",second);
    ClientRequest(1,"GET","/close",raw);
    ClientRequest(2,"HEAD","/demo/",front);
    ClientRequest(3,"GET","/slow",raw);
    ClientRequest(4,"GET","/drop",raw);
    ClientRequest(5,"GET","/",0);
    ClientRequest(6,"GET","/chunk",raw)
  ELSIF m.param[1]$ = "status" THEN
    fmt.Int(done)
  ELSIF m.param[1]$ = "expire" THEN
    D.action.d.sessionTimeout := 0;
    FOR i := 0 TO 113 DO D.Cycle END;
    D.action.d.sessionTimeout := 12000
  ELSIF m.param[1]$ = "lose-a" THEN
    a.Close
  ELSIF m.param[1]$ = "stall" THEN
    D.ActionStart("",front,FALSE); ASSERT(D.action # NIL);
    D.action.d.AddServer("127.0.0.1",raw); D.action.d.upstreamTimeout := 50
  ELSIF m.param[1]$ = "stop" THEN
    stopAt := HUtil.clock.Ticks() + 200
  ELSIF m.param[1]$ = "echo" THEN
    file := m.rq.body
  ELSE
    fmt.Str(s.label)
  END;
  m.Respond(Wh.ResponseUtf8Html(file))
END Do;

PROCEDURE Port(index: INTEGER): INTEGER;
  VAR number: ARRAY 32 OF CHAR; p: INTEGER;
BEGIN
  ProgArgs.GetArg(index,number); ASSERT(Str.IntValid(number));
  p := Str.Int(number); ASSERT((p > 0) & (p <= 65535)); RETURN p
END Port;

PROCEDURE NewBackend(port: INTEGER; IN label: ARRAY OF CHAR): S.Server;
  VAR server: S.Server; app: Backend;
BEGIN
  server := S.New("127.0.0.1",port); ASSERT(server # NIL);
  server.random := O3bbHostUtil.RandomNew();
  NEW(app); app.label := label$; app.QualidentSet("demo"); server.ServletRegister(app);
  RETURN server
END NewBackend;

PROCEDURE Run;
  VAR deadline: LONGINT;
BEGIN
  ASSERT(ProgArgs.ArgNumber() = 4);
  O3bbStartup.InitHosts;
  front := Port(0); first := Port(1); second := Port(2); raw := Port(3);
  a := NewBackend(first,"A"); b := NewBackend(second,"B");
  D.ActionStart("",front,FALSE); ASSERT(D.action # NIL);
  Console.WriteString("O3 JVM dispatcher test ready"); Console.WriteLn;
  deadline := HUtil.clock.Ticks() + 15000;
  WHILE (HUtil.clock.Ticks() < deadline) & ((stopAt = 0) OR (HUtil.clock.Ticks() < stopAt)) DO
    a.Cycle; b.Cycle; O3bbStartup.Cycle; JL.Thread.sleep(5)
  END;
  ASSERT((done = 6) & (stopAt # 0));
  O3bbStartup.Shutdown; ASSERT(D.action = NIL);
  a.Close; b.Close;
  Console.WriteString("O3 JVM dispatcher test stopped"); Console.WriteLn;
END Run;

BEGIN Run
END DispatchSmoke.
