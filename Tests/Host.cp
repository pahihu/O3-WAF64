MODULE O3bbHostCheck;
IMPORT O3bbStartup, O3hostNet, O3hostUtil, O3baseDates, O3bbPosix, StdLog;
PROCEDURE Run*;
VAR l: O3hostNet.Listener; a,b: O3hostNet.Stream; i,n,r: INTEGER;
    data, got: ARRAY 8 OF BYTE; day,utc: O3baseDates.Stamp; adr: ARRAY 256 OF CHAR;
BEGIN
    O3hostUtil.clock.Local(day); O3hostUtil.clock.Utc(utc);
    ASSERT(day.Valid() & utc.Valid(),100);
    l := O3hostNet.factory.ListenerNew("127.0.0.1",18285); ASSERT(l # NIL,101);
    ASSERT(O3hostNet.factory.ListenerNew("127.0.0.1",18285) = NIL,102);
    ASSERT(l.Accept() = NIL,103);
    a := O3hostNet.factory.StreamNew("localhost",18285); ASSERT(a # NIL,104);
    i := 0;
    REPEAT b := l.Accept(); r := O3bbPosix.usleep(1000); INC(i) UNTIL (b # NIL) OR (i = 1000);
    ASSERT(b # NIL,105); b.RemoteAdr(adr); ASSERT(adr # "",106);
    data[2] := 12; data[3] := 34; data[4] := 56;
    i := 0;
    REPEAT a.Write(data,2,3,n); r := O3bbPosix.usleep(1000); INC(i) UNTIL (n # 0) OR (i = 1000);
    ASSERT(n = 3,107);
    i := 0;
    REPEAT b.Read(got,4,3,n); r := O3bbPosix.usleep(1000); INC(i) UNTIL (n # 0) OR (i = 1000);
    ASSERT((n = 3) & (got[4] = 12) & (got[5] = 34) & (got[6] = 56),108);
    a.Close; a.Close; i := 0;
    WHILE b.IsConnected() & (i < 1000) DO r := O3bbPosix.usleep(1000); INC(i) END;
    ASSERT(~b.IsConnected(),109); b.Close; l.Close; l.Close;
    StdLog.String("Host clock, nonblocking socket and close checks OK"); StdLog.Ln
END Run;
END O3bbHostCheck.
