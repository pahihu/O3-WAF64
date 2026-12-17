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

MODULE O3bbPosix ["libSystem"];
(* Darwin ARM64 ABI. Unlike Linux, sockaddr starts with byte length and
   family; addrinfo places ai_canonname before ai_addr. No variadic calls. *)
IMPORT SYSTEM;
CONST
    PF_INET* = 2; SOCK_STREAM* = 1; IPPROTO_TCP* = 6;
    SOL_SOCKET* = 0FFFFH; SO_REUSEADDR* = 4; SO_NOSIGPIPE* = 1022H; SO_ERROR* = 1007H;
    MSG_PEEK* = 2; EINTR* = 4; EAGAIN* = 35; EINPROGRESS* = 36;
    CLOCK_REALTIME* = 0;
    ATTR_CMN_MODTIME* = 400H;
TYPE
    in_addr* = RECORD [untagged] S_un*: RECORD [untagged] S_addr*: INTEGER END END;
    sockaddr_in* = RECORD [untagged]
        sin_len*,sin_family*: SHORTCHAR; sin_port*: SHORTINT;
        sin_addr*: in_addr; sin_zero*: ARRAY [untagged] 8 OF SHORTCHAR
    END;
    Ptrsockaddr_in* = POINTER [untagged] TO sockaddr_in;
    Ptraddrinfo* = POINTER [untagged] TO addrinfo;
    addrinfo* = RECORD [align8]
        ai_flags*: SET; ai_family*,ai_socktype*,ai_protocol*,ai_addrlen*,pad*: INTEGER;
        ai_canonname*: SYSTEM.ADDRESS; ai_addr*: Ptrsockaddr_in; ai_next*: Ptraddrinfo
    END;
    pollfd* = RECORD [untagged] fd*: INTEGER; events*,revents*: SHORTINT END;
    timespec* = RECORD [align8] tv_sec*,tv_nsec*: LONGINT END;
    AttrList* = RECORD [untagged]
        bitmapcount*,reserved*: SHORTINT;
        commonattr*,volattr*,dirattr*,fileattr*,forkattr*: INTEGER
    END;
PROCEDURE [ccall] __error*(): SYSTEM.ADDRESS;
PROCEDURE [ccall] socket*(domain,kind,protocol: INTEGER): INTEGER;
PROCEDURE [ccall] close*(fd: INTEGER): INTEGER;
PROCEDURE [ccall] bind*(fd: INTEGER; VAR a: sockaddr_in; len: INTEGER): INTEGER;
PROCEDURE [ccall] connect*(fd: INTEGER; VAR a: sockaddr_in; len: INTEGER): INTEGER;
PROCEDURE [ccall] accept*(fd: INTEGER; VAR a: sockaddr_in; VAR len: INTEGER): INTEGER;
PROCEDURE [ccall] listen*(fd,backlog: INTEGER): INTEGER;
PROCEDURE [ccall] recv*(fd: INTEGER; buf: SYSTEM.ADDRESS; len: LONGINT; flags: INTEGER): LONGINT;
PROCEDURE [ccall] send*(fd: INTEGER; buf: SYSTEM.ADDRESS; len: LONGINT; flags: INTEGER): LONGINT;
PROCEDURE [ccall] setsockopt*(fd,level,option: INTEGER; value: SYSTEM.ADDRESS; len: INTEGER): INTEGER;
PROCEDURE [ccall] getsockopt*(fd,level,option: INTEGER; value: SYSTEM.ADDRESS; VAR len: INTEGER): INTEGER;
PROCEDURE [ccall] poll*(f: SYSTEM.ADDRESS; count: INTEGER; timeout: INTEGER): INTEGER;
PROCEDURE [ccall] getaddrinfo*(IN host: ARRAY [untagged] OF SHORTCHAR; service: SYSTEM.ADDRESS;
    VAR hints: addrinfo; VAR result: Ptraddrinfo): INTEGER;
PROCEDURE [ccall] freeaddrinfo*(ai: Ptraddrinfo);
PROCEDURE [ccall] htons*(port: SHORTINT): SHORTINT;
PROCEDURE [ccall] clock_gettime*(clock: INTEGER; VAR t: timespec): INTEGER;
PROCEDURE [ccall] usleep*(microseconds: INTEGER): INTEGER;
PROCEDURE [ccall] getattrlist*(IN path: ARRAY [untagged] OF SHORTCHAR; VAR attrs: AttrList;
    buf: SYSTEM.ADDRESS; size,options: LONGINT): INTEGER;
END O3bbPosix.
