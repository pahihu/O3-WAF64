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

MODULE O3bbWebClient;
(* Call Cycle on the thread that submits requests and owns their callbacks. *)
IMPORT Lists := O3baseLists, Meta, HNet := O3hostNet, HUtil := O3hostUtil,
  Wh := O3baseWebHttp, SWu := O3stdWebUtil, J := java_net, JL := java_lang;
CONST
  copyright* = Wh.copyright; license* = Wh.license;
  noStream* = 0; notConnected* = 1; timeout* = 2; badResponse* = 3;
TYPE
  Client* = POINTER TO ABSTRACT RECORD END;
  Pending = POINTER TO RECORD (Lists.Node)
    connection: SWu.Connection;
    client: Client;
    deadline: LONGINT
  END;
VAR requests: Lists.List; cycling: BOOLEAN;

PROCEDURE (c: Client) Do*(rs: Wh.Response),NEW,ABSTRACT;
PROCEDURE (c: Client) Error*(error: INTEGER),NEW,EMPTY;

PROCEDURE Target(IN authority: ARRAY OF CHAR; OUT host: ARRAY OF CHAR; OUT port: INTEGER): BOOLEAN;
  VAR uri: J.URI; text,name: JL.String;
BEGIN
  host := ""; port := 0;
  text := MKSTR(authority$); uri := J.URI.Init(MKSTR("http://").concat(text));
  name := uri.getHost();
  IF (name = NIL) OR ~text.equals(uri.getRawAuthority()) OR (uri.getRawUserInfo() # NIL) THEN
    RETURN FALSE
  END;
  IF name.length() >= LEN(host) THEN RETURN FALSE END;
  Meta.Copy(name,host); port := uri.getPort();
  IF port < 0 THEN port := 80 END;
  RETURN (port > 0) & (port <= 65535)
RESCUE (x)
  host := ""; port := 0; RETURN FALSE
END Target;

PROCEDURE Send*(rq: Wh.Request; c: Client; timeout: INTEGER);
  VAR p: Pending; stream: HNet.Stream; port, ignored: INTEGER; host: ARRAY 256 OF CHAR;
BEGIN
  ASSERT((rq # NIL) & (c # NIL) & (timeout > 0),20);
  rq.SetDefault; rq.UriHost(host,ignored);
  ASSERT((host = "") & (rq.host # ""),21);
  IF ~Target(rq.host,host,port) THEN c.Error(noStream); RETURN END;
  NEW(p); NEW(p.connection);
  p.connection.Clear; p.connection.InputMode(rq.method = "HEAD");
  p.connection.Write(rq); p.client := c;
  stream := HNet.factory.StreamNew(host,port);
  IF stream = NIL THEN c.Error(noStream); RETURN END;
  p.connection.stream := stream;
  p.deadline := HUtil.clock.Ticks() + LONG(timeout)*1000;
  IF requests = NIL THEN requests := Lists.New(NIL) END;
  requests.AddTail(p)
END Send;

PROCEDURE Complete(p: Pending; response: Wh.Response; error: INTEGER);
BEGIN
  p.connection.stream.Close; p.Remove;
  IF response # NIL THEN p.client.Do(response) ELSE p.client.Error(error) END
END Complete;

PROCEDURE Poll(p: Pending);
  VAR msg: Wh.HttpMsg; send,receive,empty: BOOLEAN;
BEGIN
  msg := p.connection.Cycle(send,receive,empty);
  IF (msg IS Wh.Response) & (msg(Wh.Response).statusCode >= 200) THEN
    Complete(p,msg(Wh.Response),0)
  ELSIF p.connection.BadFraming() OR ((msg # NIL) & ~(msg IS Wh.Response)) OR
        ((msg IS Wh.Response) & (msg(Wh.Response).statusCode = Wh.sSwitchingProtocols)) THEN
    Complete(p,NIL,badResponse)
  ELSIF ~p.connection.stream.IsConnected() THEN
    Complete(p,NIL,notConnected)
  ELSIF HUtil.clock.Ticks() >= p.deadline THEN
    Complete(p,NIL,timeout)
  END;
RESCUE (x)
  IF p.list # NIL THEN Complete(p,NIL,badResponse) ELSE THROW(x) END
END Poll;

PROCEDURE Cycle*;
  VAR queue: Lists.List; n,next: Lists.Node;
BEGIN
  IF cycling OR (requests = NIL) THEN RETURN END;
  cycling := TRUE; queue := requests; n := queue.head;
  WHILE (n # NIL) & (requests = queue) DO
    next := n.next; Poll(n(Pending)); n := next
  END;
  cycling := FALSE;
RESCUE (x)
  cycling := FALSE; THROW(x)
END Cycle;

PROCEDURE Stop*;
  VAR queue: Lists.List;
BEGIN
  queue := requests; requests := NIL;
  IF queue # NIL THEN
    WHILE queue.head # NIL DO
      queue.head(Pending).connection.stream.Close; queue.head.Remove
    END
  END
END Stop;

END O3bbWebClient.
