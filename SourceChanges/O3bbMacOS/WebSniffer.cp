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

MODULE O3bbWebSniffer;		(* äöüßÄÖÜ *)
(** Log Client-Server Communication for debugging *)
(** ToDo
adaption to UTF-8
*)
(* History
2008-05-07	wb	no changes
2008-02-15	wb	adaption to modified Lists
20.10.2005	wb	Sniffer-Ports auf 0.0.0.0 statt 127.0.0.1
22.08.2005	wb	Anpassung an Wine
01.04.2005	wb	added license-constant
22.07.2003	wb	Ported from O3webSniffer
*)
IMPORT
	Net := O3hostNet, O3bbStartup,
	Dialog,
	Ports,
	Sequencers,
	Services,
	Str := Strings,
	TMa := TextMappers,
	TMo := TextModels,
	TVi := TextViews,
	Views,
	Lists := O3baseLists,
	O3bbViews;

CONST
	copyright* = Lists.copyright;
	license* = Lists.license;

TYPE
	PNode = POINTER TO RECORD (Lists.Node)
		(* Port-Nodes für verschiedene Server-Verbindungen *)
		target : ARRAY 32 OF CHAR;
        host: ARRAY 32 OF CHAR; port,localPort: INTEGER; (* Target-IP-Adresse (127.0.0.1) + Port *)
		listener : Net.Listener; (* Lokaler Port *)
		clist : Lists.List; (* Connection-List *)
	END;

	CNode = POINTER TO RECORD (Lists.Node)
		(* Connection-Nodes zwischen Client + Server *)
		c, s : RECORD (* Client, Server *)
			stream : Net.Stream;
			buf : ARRAY 8192 OF BYTE;
			read, written : INTEGER; (* Read, Written *)
		END;
		f : TMa.Formatter;	(* Logging *)
	END;

	Sniffer = POINTER TO RECORD (Services.Action)
		(* For monitoring of TCP/IP streams *)
		plist : Lists.List; (* Port-List *)
	END;

VAR
	sniffer : Sniffer;
	normal, red, blue : TMo.Attributes;

PROCEDURE BytesToString(IN b : ARRAY OF BYTE; len : INTEGER; OUT s : ARRAY OF CHAR);
(* Aus einem Byte-Array wie es aus dem TCP-Stack kommt, einen String machen *)
	VAR
		i, k : INTEGER;
	BEGIN
		ASSERT(len >=0,20); ASSERT(LEN(s) > len,20);
		FOR i := 0 TO len - 1 DO
			IF b[i] >= 0 THEN k := b[i]
			ELSE k := 256 + b[i]
			END;
			s[i] := CHR(k);
		END;
		s[len] := 0X;
	END BytesToString;

PROCEDURE (s : Sniffer) Do;
	VAR
		n : Lists.Node;

	PROCEDURE Port(pn : PNode);
	(* Einen Port ablaufen *)
		VAR
			stream : Net.Stream;
			cn : CNode;
			n, n2 : Lists.Node;
			m : TMo.Model; adr: ARRAY 256 OF CHAR;

		PROCEDURE Connection(cn : CNode);
		(* Eine Connection abhandeln *)
			VAR
				written : INTEGER;

			PROCEDURE Write(IN f : TMa.Formatter; IN b : ARRAY OF BYTE; len : INTEGER; attr : TMo.Attributes);
				VAR
					i : INTEGER;
					s : ARRAY 16384 OF CHAR;
				BEGIN
					BytesToString(b,len,s); f.rider.SetAttr(attr);
					i := 0;
					WHILE (i< LEN(s$)) DO
						IF s[i] = 0DX THEN f.WriteLn; INC(i) (* 0AX überspringen *)
						ELSE f.WriteChar(s[i])
						END;
						INC(i);
					END;
					f.rider.Base().Domain().GetSequencer()(Sequencers.Sequencer).SetDirty(FALSE);
				END Write;

			BEGIN
				IF (cn.s.stream = NIL) OR ~cn.s.stream.IsConnected() THEN
					cn.s.stream := Net.factory.StreamNew(pn.host,pn.port);
                    IF cn.s.stream = NIL THEN cn.c.stream.Close; cn.Remove; RETURN END;
				END;
				(* Client-Daten Lesen und zum Server schicken *)
				IF (cn.s.written < cn.s.read) THEN
					cn.s.stream.Write(cn.s.buf,cn.s.written,cn.s.read - cn.s.written,written);
					INC(cn.s.written,written);
				END;
				IF (cn.s.written = cn.s.read) THEN
					REPEAT
						cn.c.stream.Read(cn.s.buf,0,LEN(cn.s.buf),cn.s.read);
						IF (cn.s.read > 0) THEN
							cn.s.stream.Write(cn.s.buf,0,cn.s.read,cn.s.written);
							Write(cn.f,cn.s.buf,cn.s.read,blue);
						ELSE cn.s.written := 0
						END;
					UNTIL (cn.s.read = 0) OR (cn.s.written < cn.s.read);
				END;
				(* Server-Daten Lesen und zum Client schicken *)
				IF (cn.c.written < cn.c.read) THEN
					cn.c.stream.Write(cn.c.buf,cn.c.written,cn.c.read - cn.c.written,written);
					INC(cn.c.written,written);
				END;
				IF (cn.c.written = cn.c.read) THEN
					REPEAT
						cn.s.stream.Read(cn.c.buf,0,LEN(cn.c.buf),cn.c.read);
						IF (cn.c.read > 0) THEN
							cn.c.stream.Write(cn.c.buf,0,cn.c.read,cn.c.written);
							Write(cn.f,cn.c.buf,cn.c.read,red);
						ELSE cn.c.written := 0
						END;
					UNTIL (cn.c.read = 0) OR (cn.c.written < cn.c.read);
				END;
				IF (~cn.c.stream.IsConnected() & ~cn.s.stream.IsConnected()) OR
				(~cn.c.stream.IsConnected() & (cn.s.written = cn.s.read)) OR
				(~cn.s.stream.IsConnected() & (cn.c.written = cn.c.read)) THEN
					cn.c.stream.Close;
					cn.s.stream.Close;
					cn.Remove;
				END;
			END Connection;

		BEGIN
			(* Erst mal sehen, ob es neue Connection-Request gibt *)
			REPEAT
				stream := pn.listener.Accept();
				IF stream # NIL THEN
					NEW(cn); cn.c.stream := stream;
					m := TMo.dir.New(); cn.f.ConnectTo(m);
					cn.c.stream.RemoteAdr(adr); cn.f.rider.SetAttr(blue); cn.f.WriteString("Client: " + adr); cn.f.WriteTab;
					cn.f.rider.SetAttr(red); cn.f.WriteString("Server: " + pn.target$); cn.f.WriteLn;
					cn.f.WriteView(O3bbViews.LineStdNew());
					Views.OpenView(TVi.dir.New(m));
					pn.clist.AddTail(cn);
				END;
			UNTIL stream = NIL;
			(* Alle Connections auf anfragen überprüfen, Daten ausgeben *)
			n := pn.clist.head;
			WHILE n # NIL DO n2 := n; Connection(n(CNode)); n := n2.next END;
		END Port;

	BEGIN	(* Sniffer.Do *)
		n := s.plist.head; WHILE (n # NIL) DO Port(n(PNode)); n := n.next END; (* alle Ports ablaufen *)
		Services.DoLater(s,Services.now); (* neu registrieren *)
	END Do;


PROCEDURE (s : Sniffer) Remove(localPort : INTEGER),NEW;
(* Port wieder freilassen *)
	VAR
		n,c : Lists.Node;
		port : ARRAY 16 OF CHAR;
	BEGIN
		Str.IntToString(localPort,port);
		n := s.plist.head;
		WHILE (n # NIL) & (n(PNode).localPort # localPort) DO n := n.next END;
		IF (n # NIL) & (n(PNode).localPort = localPort) THEN
            n(PNode).listener.Close; c:=n(PNode).clist.head;
            WHILE c#NIL DO c(CNode).c.stream.Close; IF c(CNode).s.stream#NIL THEN c(CNode).s.stream.Close END; c:=c.next END;
            n.Remove
        END;
	END Remove;


PROCEDURE (s : Sniffer) Add(IN target : ARRAY 32 OF CHAR; localPort : INTEGER; OUT res : INTEGER),NEW;
    VAR pn: PNode; i,j,k: INTEGER;
    BEGIN
        res:=1; NEW(pn); i:=0;
        WHILE (i<LEN(target$)) & (target[i]#":") DO pn.host[i]:=target[i]; INC(i) END;
        IF (i=0) OR (i>=LEN(target$)-1) THEN RETURN END;
        pn.host[i]:=0X; INC(i); k:=0;
        WHILE i<LEN(target$) DO
            j:=ORD(target[i])-ORD("0");
            IF (j<0) OR (j>9) OR (k>6553) THEN RETURN END;
            k:=k*10+j; INC(i)
        END;
        IF (k<1) OR (k>65535) OR (localPort<1) OR (localPort>65535) THEN RETURN END;
        (* Loopback only: this diagnostic proxy can expose credentials. *)
        s.Remove(localPort); pn.listener:=Net.factory.ListenerNew("127.0.0.1",localPort);
        IF pn.listener#NIL THEN pn.port:=k; pn.localPort:=localPort; pn.target:=target$;
            pn.clist:=Lists.New(NIL); s.plist.AddTail(pn); res:=0
        END;
	END Add;


PROCEDURE (s : Sniffer) Stop,NEW;
	VAR
		n, n2 : Lists.Node;
	BEGIN
		n := s.plist.head;
		WHILE n # NIL DO
			n(PNode).listener.Close;
			n2 := n(PNode).clist.head;
			WHILE n2 # NIL DO
				n2(CNode).c.stream.Close;
				IF n2(CNode).s.stream#NIL THEN n2(CNode).s.stream.Close END;
				n2 := n2.next;
			END;
			n(PNode).clist := NIL;
			n := n.next;
		END;
		s.plist := NIL;
		Services.RemoveAction(s);
	END Stop;


PROCEDURE NewSniffer():Sniffer;
(* Allocate NewSniffer and AddPort *)
	VAR s : Sniffer;
	BEGIN
		NEW(s); s.plist := Lists.New(NIL);
		Services.DoLater(s,Services.now);
		Dialog.ShowStatus("O3webSniffer.NewSniffer created");
		RETURN s
	END NewSniffer;


PROCEDURE Add*(IN target : ARRAY OF CHAR; localPort : INTEGER);
	VAR
		res : INTEGER;
	BEGIN
		IF sniffer = NIL THEN sniffer := NewSniffer() END;
		sniffer.Add(target$,localPort,res);
		ASSERT(res = 0,60);
		Dialog.ShowStatus("O3webSniffer.SnifferAdd " + target);
	END Add;

PROCEDURE Stop*;
	BEGIN
		IF sniffer # NIL THEN sniffer.Stop; sniffer := NIL END;
	END Stop;

BEGIN
	normal := TMo.dir.attr;
	red := TMo.NewColor(normal,Ports.red);
	blue := TMo.NewColor(normal,Ports.blue);
CLOSE
	Stop
END O3bbWebSniffer.
