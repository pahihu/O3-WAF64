MODULE Dialog;
(* Headless subset of the BlackBox Dialog call-hook interface. *)
IMPORT JL := java_lang;
TYPE
  String* = ARRAY 256 OF CHAR;
  CallHook* = POINTER TO ABSTRACT RECORD END;
VAR callHook-: CallHook;

PROCEDURE (h: CallHook) Call*(IN proc, errorMsg: ARRAY OF CHAR; VAR res: INTEGER), NEW, ABSTRACT;

PROCEDURE SetCallHook*(h: CallHook);
BEGIN callHook := h END SetCallHook;

PROCEDURE Call*(IN proc, errorMsg: ARRAY OF CHAR; OUT res: INTEGER);
BEGIN
  ASSERT(callHook # NIL,100);
  res := 0; callHook.Call(proc,errorMsg,res)
END Call;

PROCEDURE ShowMsg*(IN msg: ARRAY OF CHAR);
BEGIN JL.System.err.println(MKSTR(msg$)) END ShowMsg;

END Dialog.
