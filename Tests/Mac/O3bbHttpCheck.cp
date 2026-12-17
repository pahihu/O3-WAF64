MODULE O3bbHttpCheck;
IMPORT AppStartup;
PROCEDURE Run*;
BEGIN AppStartup.ServeFor(15) END Run;
END O3bbHttpCheck.
