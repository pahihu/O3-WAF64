MODULE O3bbCommand;
(* Execute trusted operator commands from the shell, without GUI startup. *)
IMPORT CPmain, ProgArgs, Dialog, O3bbStartup, AppStartup,
  JL := java_lang;

PROCEDURE Main;
  VAR command: ARRAY 8192 OF CHAR; res: INTEGER;
BEGIN
  IF ProgArgs.ArgNumber() # 1 THEN
    JL.System.err.println(MKSTR("Usage: O3bbCommand 'Module.Command(args);Module.Command'"));
    JL.System.exit(2); RETURN
  END;
  ProgArgs.GetArg(0,command);
  IF LEN(command$) >= LEN(command)-1 THEN
    JL.System.err.println(MKSTR("command too long")); JL.System.exit(2); RETURN
  END;
  O3bbStartup.InitHosts;
  Dialog.Call(command,"command error",res);
  AppStartup.Stop;
  IF res # 0 THEN JL.System.exit(res) END
RESCUE (x)
  AppStartup.Stop; THROW(x)
END Main;

BEGIN Main
END O3bbCommand.
