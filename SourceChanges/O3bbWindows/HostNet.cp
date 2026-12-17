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
(* Windows x64 nonblocking IPv4 transport (Winsock 2). *)
IMPORT SYSTEM, N := O3bbWinsock,
    H := O3hostNet, T := O3baseTypes, S := O3baseStrings;
CONST copyright* = T.copyright; license* = T.license;
TYPE
    Factory = POINTER TO LIMITED RECORD (H.Factory) END;
    Stream = POINTER TO LIMITED RECORD (H.Stream)
        fd: N.Socket; pending: BOOLEAN; remote: ARRAY 256 OF CHAR
    END;
    Listener = POINTER TO LIMITED RECORD (H.Listener) fd: N.Socket END;
VAR started: BOOLEAN;
PROCEDURE EnsureStarted(): BOOLEAN;
VAR data: ARRAY 512 OF BYTE; r: INTEGER;
    ai: N.AddrInfo; fds: N.FdSet; a: N.SockAddr;
BEGIN
    IF ~started THEN
        (* Guard the native layout at the API boundary, not just pointer width. *)
        ASSERT((SIZE(N.Socket) = 8) & (SIZE(N.SockAddr) = 16) &
            (SIZE(N.FdSet) = 520) & (SIZE(N.AddrInfo) = 48) &
            (SIZE(N.TimeVal) = 8),100);
        ASSERT((SYSTEM.ADR(fds.sockets[0]) - SYSTEM.ADR(fds) = 8) &
            (SYSTEM.ADR(ai.addrlen) - SYSTEM.ADR(ai) = 16) &
            (SYSTEM.ADR(ai.addr) - SYSTEM.ADR(ai) = 32) &
            (SYSTEM.ADR(a.ip) - SYSTEM.ADR(a) = 4),101);
        r := N.WSAStartup(202H,SYSTEM.ADR(data)); started := r = 0
    END;
    RETURN started
END EnsureStarted;
PROCEDURE Errno(): INTEGER;
BEGIN RETURN N.WSAGetLastError() END Errno;
PROCEDURE CloseFd(VAR fd: N.Socket);
VAR r: INTEGER;
BEGIN IF fd # N.INVALID_SOCKET THEN r := N.closesocket(fd); fd := N.INVALID_SOCKET END END CloseFd;
PROCEDURE Nonblocking(fd: N.Socket): BOOLEAN;
VAR one: INTEGER;
BEGIN one := 1; RETURN N.ioctlsocket(fd,N.FIONBIO,one) = 0 END Nonblocking;
PROCEDURE Poll(fd: N.Socket): INTEGER;
VAR w,e: N.FdSet; t: N.TimeVal;
BEGIN
    w.count := 1; w.sockets[0] := fd; e.count := 1; e.sockets[0] := fd;
    t.sec := 0; t.usec := 0;
    RETURN N.select(0,NIL,w,e,t)
END Poll;
PROCEDURE NewSock(): N.Socket;
VAR fd: N.Socket;
BEGIN
    fd := N.socket(N.AF_INET,N.SOCK_STREAM,N.IPPROTO_TCP);
    IF (fd # N.INVALID_SOCKET) & ~Nonblocking(fd) THEN CloseFd(fd) END;
    RETURN fd
END NewSock;
PROCEDURE Address(IN host: ARRAY OF CHAR; port: INTEGER; OUT a: N.SockAddr): BOOLEAN;
VAR hint: N.AddrInfo; res: N.PtrAddrInfo; h: ARRAY 256 OF SHORTCHAR; r: INTEGER; pa: N.PtrSockAddr;
BEGIN
    IF (port <= 0) OR (port > 65535) OR (LEN(host$) >= LEN(h)) OR ~EnsureStarted() THEN RETURN FALSE END;
    h := SHORT(host$);
    hint.flags := 0; hint.family := N.AF_INET; hint.socktype := N.SOCK_STREAM;
    hint.protocol := N.IPPROTO_TCP; hint.addrlen := 0;
    hint.addr := 0; hint.canonname := 0; hint.next := 0;
    r := N.getaddrinfo(h,NIL,hint,res);
    IF r # 0 THEN RETURN FALSE END;
    pa := SYSTEM.VAL(N.PtrSockAddr,res.addr); a := pa^;
    N.freeaddrinfo(res);
    a.port := N.htons(SYSTEM.VAL(SHORTINT,port MOD 65536));
    RETURN TRUE
END Address;
PROCEDURE Remote(IN a: N.SockAddr; OUT s: ARRAY OF CHAR);
VAR ip: INTEGER; n: ARRAY 32 OF CHAR;
BEGIN
    ip := a.ip;
    S.IntToStr(ip MOD 256,s);
    S.IntToStr(SYSTEM.LSH(ip,-8) MOD 256,n); s := s + "." + n;
    S.IntToStr(SYSTEM.LSH(ip,-16) MOD 256,n); s := s + "." + n;
    S.IntToStr(SYSTEM.LSH(ip,-24) MOD 256,n); s := s + "." + n;
    S.IntToStr((a.port MOD 256)*256 + (a.port DIV 256) MOD 256,n); s := s + ":" + n
END Remote;
PROCEDURE (f: Factory) ListenerNew(IN bindAddr: ARRAY OF CHAR; port: INTEGER): Listener;
VAR l: Listener; a: N.SockAddr; one,r: INTEGER;
BEGIN
    IF ~Address(bindAddr,port,a) THEN RETURN NIL END;
    NEW(l); l.fd := NewSock();
    IF l.fd # N.INVALID_SOCKET THEN
        one := 1; r := N.setsockopt(l.fd,N.SOL_SOCKET,N.SO_EXCLUSIVEADDRUSE,SYSTEM.ADR(one),SIZE(INTEGER));
        IF (r = 0) & (N.bind(l.fd,a,SIZE(N.SockAddr)) = 0) & (N.listen(l.fd,128) = 0) THEN RETURN l END;
        CloseFd(l.fd)
    END;
    RETURN NIL
END ListenerNew;
PROCEDURE (f: Factory) StreamNew(IN host: ARRAY OF CHAR; port: INTEGER): Stream;
VAR s: Stream; a: N.SockAddr; r: INTEGER;
BEGIN
    IF ~Address(host,port,a) THEN RETURN NIL END;
    NEW(s); s.fd := NewSock();
    IF s.fd # N.INVALID_SOCKET THEN
        Remote(a,s.remote);
        r := N.connect(s.fd,a,SIZE(N.SockAddr));
        IF r = 0 THEN RETURN s END;
        IF Errno() = N.WSAEWOULDBLOCK THEN s.pending := TRUE; RETURN s END;
        CloseFd(s.fd)
    END;
    RETURN NIL
END StreamNew;
PROCEDURE (s: Stream) Close; BEGIN CloseFd(s.fd); s.pending := FALSE END Close;
PROCEDURE (s: Stream) FINALIZE; BEGIN s.Close END FINALIZE;
PROCEDURE (s: Stream) IsConnected(): BOOLEAN;
VAR e,n,r: INTEGER; b: BYTE; got: INTEGER;
BEGIN
    IF s.fd = N.INVALID_SOCKET THEN RETURN FALSE END;
    IF s.pending THEN
        r := Poll(s.fd);
        IF r = 0 THEN RETURN TRUE ELSIF r < 0 THEN s.Close; RETURN FALSE END;
        n := SIZE(INTEGER);
        r := N.getsockopt(s.fd,N.SOL_SOCKET,N.SO_ERROR,SYSTEM.ADR(e),n);
        IF (r # 0) OR (e # 0) THEN s.Close; RETURN FALSE END;
        s.pending := FALSE
    END;
    got := N.recv(s.fd,SYSTEM.ADR(b),1,N.MSG_PEEK);
    IF got > 0 THEN RETURN TRUE END;
    IF got < 0 THEN e := Errno(); IF (e = N.WSAEWOULDBLOCK) OR (e = N.WSAEINTR) THEN RETURN TRUE END END;
    s.Close; RETURN FALSE
END IsConnected;
PROCEDURE (s: Stream) RemoteAdr(OUT adr: ARRAY OF CHAR); BEGIN adr := s.remote$ END RemoteAdr;
PROCEDURE (s: Stream) Read(VAR b: ARRAY OF BYTE; beg,len: INTEGER; OUT read: INTEGER);
VAR n: INTEGER; e: INTEGER;
BEGIN
    ASSERT((beg >= 0) & (len > 0) & (beg <= LEN(b)-len),20);
    read := 0;
    IF (s.fd # N.INVALID_SOCKET) & ~s.pending THEN
        n := N.recv(s.fd,SYSTEM.ADR(b)+beg,len,0);
        IF n > 0 THEN read := n
        ELSIF n = 0 THEN s.Close
        ELSE e := Errno(); IF (e # N.WSAEWOULDBLOCK) & (e # N.WSAEINTR) THEN s.Close END
        END
    END
END Read;
PROCEDURE (s: Stream) Write(IN b: ARRAY OF BYTE; beg,len: INTEGER; OUT written: INTEGER);
VAR n: INTEGER; e: INTEGER;
BEGIN
    ASSERT((beg >= 0) & (len > 0) & (beg <= LEN(b)-len),20);
    written := 0;
    IF s.IsConnected() & ~s.pending THEN
        n := N.send(s.fd,SYSTEM.ADR(b)+beg,len,0);
        IF n >= 0 THEN written := n
        ELSE e := Errno(); IF (e # N.WSAEWOULDBLOCK) & (e # N.WSAEINTR) THEN s.Close END END
    END
END Write;
PROCEDURE (l: Listener) Accept(): Stream;
VAR s: Stream; a: N.SockAddr; n: INTEGER;
BEGIN
    IF l.fd = N.INVALID_SOCKET THEN RETURN NIL END;
    n := SIZE(N.SockAddr); NEW(s);
    s.fd := N.accept(l.fd,a,n);
    IF s.fd = N.INVALID_SOCKET THEN RETURN NIL END;
    IF ~Nonblocking(s.fd) THEN s.Close; RETURN NIL END;
    Remote(a,s.remote); RETURN s
END Accept;
PROCEDURE (l: Listener) Close; BEGIN CloseFd(l.fd) END Close;
PROCEDURE (l: Listener) FINALIZE; BEGIN l.Close END FINALIZE;
PROCEDURE New*(): H.Factory;
VAR f: Factory;
BEGIN NEW(f); RETURN f END New;
END O3bbHostNet.
