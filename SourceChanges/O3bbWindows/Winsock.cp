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

MODULE O3bbWinsock ["WS2_32.dll"];
IMPORT SYSTEM;
CONST
    AF_INET* = 2; SOCK_STREAM* = 1; IPPROTO_TCP* = 6;
    INVALID_SOCKET* = -1; SOL_SOCKET* = 65535; SO_ERROR* = 4103;
    SO_EXCLUSIVEADDRUSE* = -5; FIONBIO* = -2147195266;
    WSAEINTR* = 10004; WSAEWOULDBLOCK* = 10035;
    WSAEINPROGRESS* = 10036; WSAEALREADY* = 10037;
    MSG_PEEK* = 2;
TYPE
    Socket* = SYSTEM.ADDRESS;
    PSTR* = POINTER [untagged] TO ARRAY [untagged] OF SHORTCHAR;
    SockAddr* = RECORD [untagged]
        family*, port*: SHORTINT; ip*: INTEGER;
        zero*: ARRAY [untagged] 8 OF BYTE
    END;
    PtrSockAddr* = POINTER [untagged] TO SockAddr;
    AddrInfo* = RECORD [align8]
        flags*, family*, socktype*, protocol*: INTEGER;
        addrlen*: SYSTEM.ADDRESS; canonname*, addr*, next*: SYSTEM.ADDRESS
    END;
    PtrAddrInfo* = POINTER [untagged] TO AddrInfo;
    FdSet* = RECORD [align8]
        count*, padding*: INTEGER;
        sockets*: ARRAY [untagged] 64 OF Socket
    END;
    TimeVal* = RECORD [untagged] sec*, usec*: INTEGER END;
PROCEDURE [ms64] WSAStartup*(version: SHORTINT; data: SYSTEM.ADDRESS): INTEGER;
PROCEDURE [ms64] WSACleanup*(): INTEGER;
PROCEDURE [ms64] WSAGetLastError*(): INTEGER;
PROCEDURE [ms64] socket*(af, kind, protocol: INTEGER): Socket;
PROCEDURE [ms64] closesocket*(s: Socket): INTEGER;
PROCEDURE [ms64] ioctlsocket*(s: Socket; command: INTEGER; VAR value: INTEGER): INTEGER;
PROCEDURE [ms64] bind*(s: Socket; VAR a: SockAddr; len: INTEGER): INTEGER;
PROCEDURE [ms64] listen*(s: Socket; backlog: INTEGER): INTEGER;
PROCEDURE [ms64] connect*(s: Socket; VAR a: SockAddr; len: INTEGER): INTEGER;
PROCEDURE [ms64] accept*(s: Socket; VAR a: SockAddr; VAR len: INTEGER): Socket;
PROCEDURE [ms64] send*(s: Socket; b: SYSTEM.ADDRESS; len, flags: INTEGER): INTEGER;
PROCEDURE [ms64] recv*(s: Socket; b: SYSTEM.ADDRESS; len, flags: INTEGER): INTEGER;
PROCEDURE [ms64] setsockopt*(s: Socket; level, name: INTEGER; value: SYSTEM.ADDRESS; len: INTEGER): INTEGER;
PROCEDURE [ms64] getsockopt*(s: Socket; level, name: INTEGER; value: SYSTEM.ADDRESS; VAR len: INTEGER): INTEGER;
PROCEDURE [ms64] select*(ignored: INTEGER; VAR [nil] rd, wr, err: FdSet; VAR timeout: TimeVal): INTEGER;
PROCEDURE [ms64] getaddrinfo*(host, service: PSTR; VAR hints: AddrInfo; VAR result: PtrAddrInfo): INTEGER;
PROCEDURE [ms64] freeaddrinfo*(result: PtrAddrInfo);
PROCEDURE [ms64] htons*(port: SHORTINT): SHORTINT;
END O3bbWinsock.
