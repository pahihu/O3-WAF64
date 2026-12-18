MODULE HostNetSmoke;
  IMPORT CPmain, Console, H := O3hostNet, J := O3bbHostNet, JL := java_lang;
  VAR l, conflict: H.Listener; client, peer: H.Stream;
      port, i, n, got, sent: INTEGER; data, recv: ARRAY 32 OF BYTE;
      addr: ARRAY 256 OF CHAR;
BEGIN
  H.Set(J.New());
  l := H.factory.ListenerNew("127.0.0.1",0); ASSERT(l # NIL);
  port := J.LocalPort(l); ASSERT(port > 0);
  ASSERT(l.Accept() = NIL);
  conflict := H.factory.ListenerNew("127.0.0.1",port); ASSERT(conflict = NIL);
  ASSERT(H.factory.StreamNew("127.0.0.1",-1) = NIL);
  client := H.factory.StreamNew("127.0.0.1",port); ASSERT(client # NIL);
  i := 0; peer := NIL;
  WHILE (peer = NIL) & (i < 500) DO
    ASSERT(client.IsConnected()); peer := l.Accept(); INC(i); JL.Thread.sleep(2)
  END;
  ASSERT(peer # NIL);
  peer.RemoteAdr(addr); ASSERT(addr # "");
  peer.Read(recv,3,7,n); ASSERT(n = 0);
  data[3] := -128; data[4] := -1; data[5] := 0; data[6] := 127;
  i := 0; sent := 0; got := 0;
  WHILE (got < 4) & (i < 500) DO
    IF sent < 4 THEN client.Write(data,3+sent,4-sent,n); INC(sent,n) END;
    peer.Read(recv,8+got,4-got,n); INC(got,n); INC(i); JL.Thread.sleep(2)
  END;
  ASSERT((sent = 4) & (got = 4));
  FOR i := 0 TO 3 DO ASSERT(recv[8+i] = data[3+i]) END;
  ASSERT((recv[7] = 0) & (recv[12] = 0));
  client.Close; client.Close; ASSERT(~client.IsConnected());
  i := 0;
  WHILE peer.IsConnected() & (i < 500) DO
    peer.Read(recv,0,1,n); INC(i); JL.Thread.sleep(2)
  END;
  ASSERT(~peer.IsConnected()); peer.Close;
  l.Close; l.Close; ASSERT(l.Accept() = NIL);
  Console.WriteString("O3 JVM nonblocking sockets OK"); Console.WriteLn
END HostNetSmoke.
