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
(* macOS ARM64 nonblocking IPv4 transport. *)
IMPORT SYSTEM, N := O3bbPosix, I := DarwinNetIoctl, X := DarwinNetExt,
    H := O3hostNet, T := O3baseTypes, S := O3baseStrings;
CONST copyright* = T.copyright; license* = T.license;
    pollIn = 1; pollOut = 4;
TYPE
    Factory = POINTER TO LIMITED RECORD (H.Factory) END;
    Stream = POINTER TO LIMITED RECORD (H.Stream)
        fd: INTEGER; pending: BOOLEAN; remote: ARRAY 256 OF CHAR
    END;
    Listener = POINTER TO LIMITED RECORD (H.Listener) fd: INTEGER END;
PROCEDURE Errno(): INTEGER;
VAR e: INTEGER;
BEGIN SYSTEM.GET(N.__error(), e); RETURN e END Errno;
PROCEDURE CloseFd(VAR fd: INTEGER);
VAR r: INTEGER;
BEGIN IF fd >= 0 THEN r := N.close(fd); fd := -1 END END CloseFd;
PROCEDURE Poll(fd: INTEGER; events: SHORTINT): INTEGER;
VAR p: ARRAY [untagged] 1 OF N.pollfd ; r: INTEGER;
BEGIN
    p[0].fd := fd; p[0].events := events; p[0].revents := 0;
    r := N.poll(SYSTEM.ADR(p[0]), 1, 0);
    IF r > 0 THEN RETURN p[0].revents END;
    RETURN 0
END Poll;
PROCEDURE Configure(fd: INTEGER): BOOLEAN;
VAR one: INTEGER;
BEGIN
    one := 1;
    RETURN (I.Ioctl(fd,I.FIONBIO,SYSTEM.ADR(one)) = 0) &
        (N.setsockopt(fd,N.SOL_SOCKET,N.SO_NOSIGPIPE,SYSTEM.ADR(one),SIZE(INTEGER)) = 0)
END Configure;
PROCEDURE NewSock(): INTEGER;
VAR fd: INTEGER;
BEGIN
    fd := N.socket(N.PF_INET,N.SOCK_STREAM,N.IPPROTO_TCP);
    IF (fd >= 0) & ~Configure(fd) THEN CloseFd(fd) END;
    RETURN fd
END NewSock;
PROCEDURE Address(IN host: ARRAY OF CHAR; port: INTEGER; OUT a: N.sockaddr_in): BOOLEAN;
VAR hint: N.addrinfo; res: N.Ptraddrinfo; h: ARRAY 256 OF SHORTCHAR; r: INTEGER; pa: N.Ptrsockaddr_in;
BEGIN
    IF (port <= 0) OR (port > 65535) OR (LEN(host$) >= LEN(h)) THEN RETURN FALSE END;
    h := SHORT(host$);
    hint.ai_flags := {}; hint.ai_family := N.PF_INET; hint.ai_socktype := N.SOCK_STREAM;
    hint.ai_protocol := N.IPPROTO_TCP; hint.ai_addrlen := 0;
    hint.pad := 0; hint.ai_addr := NIL; hint.ai_canonname := 0; hint.ai_next := NIL;
    r := N.getaddrinfo(h, 0, hint, res);
    IF r # 0 THEN RETURN FALSE END;
    pa := res.ai_addr; a := pa^;
    N.freeaddrinfo(res);
    a.sin_port := X.htons(port);
    RETURN TRUE
END Address;
PROCEDURE Remote(IN a: N.sockaddr_in; OUT s: ARRAY OF CHAR);
VAR ip: INTEGER; n: ARRAY 32 OF CHAR;
BEGIN
    ip := a.sin_addr.S_un.S_addr;
    S.IntToStr(ip MOD 256,s);
    S.IntToStr(SYSTEM.LSH(ip,-8) MOD 256,n); s := s + "." + n;
    S.IntToStr(SYSTEM.LSH(ip,-16) MOD 256,n); s := s + "." + n;
    S.IntToStr(SYSTEM.LSH(ip,-24) MOD 256,n); s := s + "." + n;
    S.IntToStr((a.sin_port MOD 256)*256 + (a.sin_port DIV 256) MOD 256,n); s := s + ":" + n
END Remote;
PROCEDURE (f: Factory) ListenerNew(IN bindAddr: ARRAY OF CHAR; port: INTEGER): Listener;
VAR l: Listener; a: N.sockaddr_in; one,r: INTEGER;
BEGIN
    IF ~Address(bindAddr,port,a) THEN RETURN NIL END;
    NEW(l); l.fd := NewSock();
    IF l.fd >= 0 THEN
        one := 1; r := N.setsockopt(l.fd,N.SOL_SOCKET,N.SO_REUSEADDR,SYSTEM.ADR(one),SIZE(INTEGER));
        IF (r = 0) & (N.bind(l.fd,a,SIZE(N.sockaddr_in)) = 0) & (N.listen(l.fd,128) = 0) THEN RETURN l END;
        CloseFd(l.fd)
    END;
    RETURN NIL
END ListenerNew;
PROCEDURE (f: Factory) StreamNew(IN host: ARRAY OF CHAR; port: INTEGER): Stream;
VAR s: Stream; a: N.sockaddr_in; r: INTEGER;
BEGIN
    IF ~Address(host,port,a) THEN RETURN NIL END;
    NEW(s); s.fd := NewSock();
    IF s.fd >= 0 THEN
        Remote(a,s.remote);
        r := N.connect(s.fd,a,SIZE(N.sockaddr_in));
        IF r = 0 THEN RETURN s END;
        IF Errno() = N.EINPROGRESS THEN s.pending := TRUE; RETURN s END;
        CloseFd(s.fd)
    END;
    RETURN NIL
END StreamNew;
PROCEDURE (s: Stream) Close; BEGIN CloseFd(s.fd); s.pending := FALSE END Close;
PROCEDURE (s: Stream) FINALIZE; BEGIN s.Close END FINALIZE;
PROCEDURE (s: Stream) IsConnected(): BOOLEAN;
VAR e,n,r: INTEGER; b: BYTE; got: SYSTEM.ADDRESS;
BEGIN
    IF s.fd < 0 THEN RETURN FALSE END;
    IF s.pending THEN
        IF Poll(s.fd,pollOut) = 0 THEN RETURN TRUE END;
        n := SIZE(INTEGER);
        r := N.getsockopt(s.fd,N.SOL_SOCKET,N.SO_ERROR,SYSTEM.ADR(e),n);
        IF (r # 0) OR (e # 0) THEN s.Close; RETURN FALSE END;
        s.pending := FALSE
    END;
    got := N.recv(s.fd,SYSTEM.ADR(b),1,N.MSG_PEEK);
    IF got > 0 THEN RETURN TRUE END;
    IF got < 0 THEN e := Errno(); IF (e = N.EAGAIN) OR (e = N.EINTR) THEN RETURN TRUE END END;
    s.Close; RETURN FALSE
END IsConnected;
PROCEDURE (s: Stream) RemoteAdr(OUT adr: ARRAY OF CHAR); BEGIN adr := s.remote$ END RemoteAdr;
PROCEDURE (s: Stream) Read(VAR b: ARRAY OF BYTE; beg,len: INTEGER; OUT read: INTEGER);
VAR n: SYSTEM.ADDRESS; e: INTEGER;
BEGIN
    ASSERT((beg >= 0) & (len > 0) & (beg <= LEN(b)-len),20);
    read := 0;
    IF (s.fd >= 0) & ~s.pending THEN
        n := N.recv(s.fd,SYSTEM.ADR(b)+beg,len,0);
        IF n > 0 THEN read := SHORT(n)
        ELSIF n = 0 THEN s.Close
        ELSE e := Errno(); IF (e # N.EAGAIN) & (e # N.EINTR) THEN s.Close END
        END
    END
END Read;
PROCEDURE (s: Stream) Write(IN b: ARRAY OF BYTE; beg,len: INTEGER; OUT written: INTEGER);
VAR n: SYSTEM.ADDRESS; e: INTEGER;
BEGIN
    ASSERT((beg >= 0) & (len > 0) & (beg <= LEN(b)-len),20);
    written := 0;
    IF s.IsConnected() & ~s.pending THEN
        n := N.send(s.fd,SYSTEM.ADR(b)+beg,len,0);
        IF n >= 0 THEN written := SHORT(n)
        ELSE e := Errno(); IF (e # N.EAGAIN) & (e # N.EINTR) THEN s.Close END END
    END
END Write;
PROCEDURE (l: Listener) Accept(): Stream;
VAR s: Stream; a: N.sockaddr_in; n: INTEGER;
BEGIN
    IF l.fd < 0 THEN RETURN NIL END;
    n := SIZE(N.sockaddr_in); NEW(s);
    s.fd := N.accept(l.fd,a,n);
    IF s.fd < 0 THEN RETURN NIL END;
    IF ~Configure(s.fd) THEN s.Close; RETURN NIL END;
    Remote(a,s.remote); RETURN s
END Accept;
PROCEDURE (l: Listener) Close; BEGIN CloseFd(l.fd) END Close;
PROCEDURE (l: Listener) FINALIZE; BEGIN l.Close END FINALIZE;
PROCEDURE New*(): H.Factory;
VAR f: Factory;
BEGIN
    ASSERT((SIZE(N.sockaddr_in)=16) & (SIZE(N.addrinfo)=48) & (SIZE(N.pollfd)=8),100);
    NEW(f); RETURN f
END New;
END O3bbHostNet.
