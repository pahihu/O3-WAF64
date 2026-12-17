(* GPLv3
	Copyright (C) 1998 - 2009, Werner Braun,
			O³ Software GmbH & Co. KG, Germany
			http://www.o3-software.de

	This program is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*)

MODULE O3bbHostNet;
(* Nonblocking TCP transport for the existing O3 server cycle. *)
IMPORT H := O3hostNet, T := O3baseTypes, S := O3baseStrings,
  N := java_net, C := java_nio_channels, B := java_nio,
  SPI := java_nio_channels_spi, JL := java_lang;

CONST copyright* = T.copyright; license* = T.license;
TYPE
  Factory = POINTER TO LIMITED RECORD (H.Factory) END;
  Stream = POINTER TO LIMITED RECORD (H.Stream)
    ch: C.SocketChannel;
    remote: ARRAY 256 OF CHAR
  END;
  Listener = POINTER TO LIMITED RECORD (H.Listener)
    ch: C.ServerSocketChannel
  END;

PROCEDURE Address(IN host: ARRAY OF CHAR; port: INTEGER): N.InetSocketAddress;
BEGIN
  IF (port < 0) OR (port > 65535) THEN RETURN NIL END;
  IF host = "" THEN RETURN N.InetSocketAddress.Init(port) END;
  RETURN N.InetSocketAddress.Init(MKSTR(host$),port)
END Address;

PROCEDURE Remote(a: N.InetSocketAddress; OUT adr: ARRAY OF CHAR);
  VAR ip: JL.String; num: ARRAY 32 OF CHAR; chars: POINTER TO ARRAY OF CHAR;
      i,n: INTEGER;
BEGIN
  ip := a.getAddress().getHostAddress(); chars := ip.toCharArray();
  S.IntToStr(a.getPort(),num);
  n := LEN(chars); adr := "";
  IF n + LEN(num$) + 4 < LEN(adr) THEN
    i := 0;
    IF a.getAddress() IS N.Inet6Address THEN adr[0] := "["; INC(i) END;
    FOR n := 0 TO LEN(chars)-1 DO adr[i] := chars[n]; INC(i) END;
    IF a.getAddress() IS N.Inet6Address THEN adr[i] := "]"; INC(i) END;
    adr[i] := ":"; INC(i);
    FOR n := 0 TO LEN(num$)-1 DO adr[i] := num[n]; INC(i) END;
    adr[i] := 0X
  END
END Remote;

PROCEDURE (s: Stream) Close;
  VAR ch: C.SocketChannel;
BEGIN
  ch := s.ch; s.ch := NIL;
  IF ch # NIL THEN ch.close() END
RESCUE (x)
END Close;

PROCEDURE (l: Listener) Close;
  VAR ch: C.ServerSocketChannel;
BEGIN
  ch := l.ch; l.ch := NIL;
  IF ch # NIL THEN ch.close() END
RESCUE (x)
END Close;

PROCEDURE OpenListener(l: Listener; IN bindAddr: ARRAY OF CHAR; port: INTEGER): H.Listener;
  VAR a: N.InetSocketAddress; ignored: C.SelectableChannel;
BEGIN
  a := Address(bindAddr,port);
  IF (a = NIL) OR a.isUnresolved() THEN RETURN NIL END;
  l.ch := C.ServerSocketChannel.open();
  l.ch.socket().setReuseAddress(TRUE);
  ignored := l.ch.configureBlocking(FALSE);
  l.ch := l.ch.bind(a,128);
  RETURN l
RESCUE (x)
  IF l # NIL THEN l.Close END;
  RETURN NIL
END OpenListener;

PROCEDURE (f: Factory) ListenerNew(IN bindAddr: ARRAY OF CHAR; port: INTEGER): H.Listener;
  VAR l: Listener;
BEGIN NEW(l); RETURN OpenListener(l,bindAddr,port) END ListenerNew;

PROCEDURE OpenStream(s: Stream; IN host: ARRAY OF CHAR; port: INTEGER): H.Stream;
  VAR a: N.InetSocketAddress; ignored: C.SelectableChannel; connected: BOOLEAN;
BEGIN
  IF (host = "") OR (port <= 0) THEN RETURN NIL END;
  a := Address(host,port);
  IF (a = NIL) OR a.isUnresolved() THEN RETURN NIL END;
  Remote(a,s.remote);
  s.ch := C.SocketChannel.open();
  ignored := s.ch.configureBlocking(FALSE);
  connected := s.ch.connect(a);
  RETURN s
RESCUE (x)
  IF s # NIL THEN s.Close END;
  RETURN NIL
END OpenStream;

PROCEDURE (f: Factory) StreamNew(IN host: ARRAY OF CHAR; port: INTEGER): H.Stream;
  VAR s: Stream;
BEGIN NEW(s); RETURN OpenStream(s,host,port) END StreamNew;

PROCEDURE Ready(s: Stream): BOOLEAN;
BEGIN
  IF (s.ch = NIL) OR ~s.ch.isOpen() THEN RETURN FALSE END;
  IF s.ch.isConnectionPending() THEN RETURN s.ch.finishConnect() END;
  RETURN s.ch.isConnected()
RESCUE (x)
  s.Close; RETURN FALSE
END Ready;

PROCEDURE (s: Stream) IsConnected(): BOOLEAN;
  VAR ready: BOOLEAN;
BEGIN
  ready := Ready(s);
  RETURN (s.ch # NIL) & (ready OR s.ch.isConnectionPending())
END IsConnected;

PROCEDURE (s: Stream) RemoteAdr(OUT adr: ARRAY OF CHAR);
BEGIN adr := s.remote$ END RemoteAdr;

PROCEDURE ReadBytes(s: Stream; VAR b: ARRAY OF BYTE; beg,len: INTEGER; OUT read: INTEGER);
  VAR n: INTEGER;
BEGIN
  read := 0;
  IF (len > 0) & Ready(s) THEN
    n := s.ch.read(B.ByteBuffer.wrap(b,beg,len));
    IF n < 0 THEN s.Close ELSE read := n END
  END
RESCUE (x)
  read := 0; s.Close
END ReadBytes;

PROCEDURE (s: Stream) Read(VAR b: ARRAY OF BYTE; beg,len: INTEGER; OUT read: INTEGER);
BEGIN
  ASSERT((beg >= 0) & (len >= 0) & (beg <= LEN(b)-len),20);
  ReadBytes(s,b,beg,len,read)
END Read;

PROCEDURE WriteBytes(s: Stream; IN b: ARRAY OF BYTE; beg,len: INTEGER; OUT written: INTEGER);
BEGIN
  written := 0;
  IF (len > 0) & Ready(s) THEN
    written := s.ch.write(B.ByteBuffer.wrap(b,beg,len))
  END
RESCUE (x)
  written := 0; s.Close
END WriteBytes;

PROCEDURE (s: Stream) Write(IN b: ARRAY OF BYTE; beg,len: INTEGER; OUT written: INTEGER);
BEGIN
  ASSERT((beg >= 0) & (len >= 0) & (beg <= LEN(b)-len),20);
  WriteBytes(s,b,beg,len,written)
END Write;

PROCEDURE AcceptStream(l: Listener; s: Stream): H.Stream;
  VAR ignored: C.SelectableChannel;
BEGIN
  IF l.ch = NIL THEN RETURN NIL END;
  s.ch := l.ch.accept();
  IF s.ch = NIL THEN RETURN NIL END;
  ignored := s.ch.configureBlocking(FALSE);
  Remote(s.ch.getRemoteAddress()(N.InetSocketAddress),s.remote);
  RETURN s
RESCUE (x)
  IF s # NIL THEN s.Close END;
  RETURN NIL
END AcceptStream;

PROCEDURE (l: Listener) Accept(): H.Stream;
  VAR s: Stream;
BEGIN NEW(s); RETURN AcceptStream(l,s) END Accept;

PROCEDURE LocalPort*(l: H.Listener): INTEGER;
BEGIN
  IF (l # NIL) & (l IS Listener) & (l(Listener).ch # NIL) THEN
    RETURN l(Listener).ch.socket().getLocalPort()
  END;
  RETURN -1
END LocalPort;

PROCEDURE New*(): H.Factory;
  VAR f: Factory;
BEGIN NEW(f); RETURN f END New;

END O3bbHostNet.
