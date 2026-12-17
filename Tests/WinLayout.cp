MODULE O3bbLayoutCheck;
IMPORT SYSTEM, StdLog;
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
PROCEDURE Run*;
VAR ai: AddrInfo; fds: FdSet; a: SockAddr;
BEGIN
    ASSERT((SIZE(Socket) = 8) & (SIZE(SockAddr) = 16) &
        (SIZE(FdSet) = 520) & (SIZE(AddrInfo) = 48) &
        (SIZE(TimeVal) = 8),100);
    ASSERT((SYSTEM.ADR(fds.sockets[0]) - SYSTEM.ADR(fds) = 8) &
        (SYSTEM.ADR(ai.addrlen) - SYSTEM.ADR(ai) = 16) &
        (SYSTEM.ADR(ai.addr) - SYSTEM.ADR(ai) = 32) &
        (SYSTEM.ADR(a.ip) - SYSTEM.ADR(a) = 4),101);
    StdLog.String("Winsock x64 record sizes and field offsets OK"); StdLog.Ln
END Run;
END O3bbLayoutCheck.
