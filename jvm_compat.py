"""Narrow, checked source adaptations for GPCP; native ODCs stay authoritative."""

def adapt(module, source):
    if module == "O3hostSqlDb":
        source = checked(source, '\tdbMsSql* = 2;',
                         '\tdbH2* = 3;\n\tdbPostgres* = 4;\n\tdbMsSql* = 2;', module)
    if module in ("AppMovies", "O3stdWebUser"):
        # H2 and PostgreSQL index names are scoped to the schema. The original code
        # assumes that the same index name can be used on two tables.
        host = "O3hostSqlDb" if module == "AppMovies" else "HSqlDb"
        space = "" if module == "AppMovies" else " "
        old = 'sm.con.ExecN("create index " + column + "_idx on " + tabnam + "' + space + '(" + column + ")");'
        source = checked(source, old,
                         f'IF sm.con.Dbms() IN {{{host}.dbH2,{host}.dbPostgres}} THEN\n'
                         '\t\t\t\tsm.con.ExecN("create index if not exists " + tabnam + "_" + column'
                         ' + "_idx on " + tabnam + " (" + column + ")")\n'
                         '\t\t\tELSE ' + old + '\n\t\t\tEND;', module)
        source = checked(source, "IF new THEN\n",
                         f"IF new OR (sm.con.Dbms() IN {{{host}.dbH2,{host}.dbPostgres}}) THEN\n", module)
    if module == "O3bbMeta":
        source = checked(source, "\tMeta,\n", "\tMeta, JL := java_lang,\n", module)
        start = source.index("TYPE\n")
        end = source.index("PROCEDURE PutVal*")
        source = source[:start] + """PROCEDURE PutInt(IN item: Meta.Item; IN name: ARRAY OF CHAR; value: INTEGER);
  VAR field: Meta.Item;
BEGIN
  item.Lookup(name,field); field.PutIntVal(value)
END PutInt;

""" + source[end:]
        source = checked(source, "VAR target : Meta.Item; mod, type : Meta.Name;\n\t\tqualident : ARRAY 256 OF CHAR; ok : BOOLEAN;", "VAR target : Meta.Item; qualident : Meta.Name; ok : BOOLEAN;", module)
        source = checked(source, "date : Date; time : Time; stamp : Stamp;", "date : Dates.Date; time : Dates.Time; stamp : Dates.Stamp;", module)
        source = checked(source, "item.obj = Meta.varObj", "item.obj IN {Meta.varObj, Meta.fieldObj}", module)
        source = checked(source, "item.PutLongVal(Strings.Int(s))", "item.PutLongVal(JL.Long.parseLong(MKSTR(s$)))", module)
        source = checked(source, "item.PutPtrVal(target.New())", "item.PutPtrVal(Meta.NewNamed(s))", module)
        source = checked(source, 'item.GetTypeName(mod,type); qualident := mod + "." + type;', "item.TypeName(qualident);", module)
        for typ, args, fields in (
            ("date", '"",s', ("year", "month", "day")),
            ("time", "s", ("hour", "minute", "second")),
            ("stamp", "s", ("year", "month", "day", "hour", "minute", "second", "msec")),
        ):
            source = checked(source, f"{typ}.val.StrSet({args}); item.PutVal({typ},ok)",
                             f"{typ}.StrSet({args}); ok := TRUE;\n\t\t\t\t" +
                             "; ".join(f'PutInt(item,"{field}",{typ}.{field})' for field in fields),
                             module)
        source = checked(source, "IF item.BaseTyp() = Meta.charTyp THEN\n\t\t\t\titem.PutStringVal(s,ok)\n\t\t\tELSE ok := FALSE\n\t\t\tEND;", "item.PutStringVal(s,ok);", module)
        source = checked(source, "ASSERT(ok,106)\n\t\tEND", "ASSERT(ok,106)\n\t\tELSE HALT(107)\n\t\tEND", module)
        source = checked(source, "IN var, val", "IN path, val", module)
        source = checked(source, 'ASSERT(var # "", 20);', 'ASSERT(path # "", 20);', module)
        source = checked(source, "Meta.LookupPath(var,item)", "Meta.LookupPath(path,item)", module)
    if module == "O3stdFiles":
        # Consume the closing quote before reading the next token.
        old = "\t\t\t\t\ts[i] := 0X;\n"
        if source.count(old) != 3:
            raise ValueError(module + ": compatibility source changed")
        source = source.replace(old, old + "\t\t\t\t\tIF ~rd.end THEN rd.Char(ch) END;\n", 2)
        source = checked(source, "\t\t\t\tfile.Close;\n\t\t\tEND;", "\t\t\tEND;\n\t\t\tfile.Close;", module)
    if module == "AppStartup":
        start = source.index("\tBConfig :=")
        end = source.index("\tAppMovies;", start)
        source = source[:start] + ("\tO3bbStartup, O3hostUtil, JL := java_lang,\n"
                                   "\tO3baseDates, O3baseTypes, O3baseWebElements, O3baseWebElements2,\n"
                                   "\tDB := O3hostSqlDb, SqlObjects := O3stdSqlObj, Meta,\n") + source[end:]
        source = checked(source, "openBrowser* : BOOLEAN;",
                         "openBrowser* : BOOLEAN; (* retained for configuration compatibility *)\n"
                         "\tjdbcUrl*: ARRAY 1024 OF CHAR;\n\tpm: SObjects.PmDir; db: DB.Connection;", module)
        source = checked(source, "VAR om : Objects.ObjectManager; pm : Objects.PersistenceManager;",
                         "VAR om : Objects.ObjectManager; cls: JL.Class;\n"
                         "\t\tfactory: DB.Factory; password: JL.String; admin: ARRAY 128 OF CHAR;", module)
        source = checked(source, "\t\t(* Object-Manager *)", """\t\tIF BWs.action # NIL THEN RETURN END;
        O3bbStartup.InitHosts;
        (* Resolve original registrations before deserializing App/Objects. *)
        cls := JL.Class.forName(MKSTR("CP.O3stdWebUser.O3stdWebUser"));
        cls := JL.Class.forName(MKSTR("CP.AppMovies.AppMovies"));
        BWs.ActionStart(httpAddr,httpPort,httpPortMax);
        ASSERT(BWs.action # NIL,101);
\t\t(* Object-Manager *)""", module)
        source = checked(source, '\t\tpm := SObjects.PmDirNew("App/Objects"); ASSERT(pm # NIL,100);\n'
                         '\t\tom := Objects.OmNew(pm);', """\t\tadmin := "Admin";
        IF jdbcUrl = "" THEN
            pm := SObjects.PmDirNew("App/Objects"); ASSERT(pm # NIL,100);
            om := Objects.OmNew(pm)
        ELSE
            password := JL.System.getenv(MKSTR("O3_WAF_ADMIN_PASSWORD"));
            IF (password = NIL) OR (password.length() = 0) OR (password.length() >= LEN(admin)) THEN
                THROW(JL.IllegalStateException.Init(MKSTR("SQL startup requires O3_WAF_ADMIN_PASSWORD")))
            END;
            Meta.Copy(password,admin);
            factory := DB.Get("JDBC"); db := factory.New(jdbcUrl);
            IF db = NIL THEN
                THROW(JL.IllegalStateException.Init(MKSTR("Cannot connect to the JDBC database")))
            END;
            cls := JL.Class.forName(MKSTR("CP.O3baseObjects3.O3baseObjects3"));
            om := Objects.OmNew(SqlObjects.PmNew(SqlObjects.SmNew(db)))
        END;""", module)
        source = checked(source, 'SWuser.AdminCreate(om,BWs.action.s.Servlets(),"Admin");',
                         'SWuser.AdminCreate(om,BWs.action.s.Servlets(),admin);\n'
                         '\t\t\tIF db # NIL THEN om.pm.Flush END;', module)
        source = checked(source, "\t\tBWs.ActionStart(httpAddr,httpPort,httpPortMax);\t\t(* start WebServer *)\n", "", module)
        source = checked(source, "\t\t\t(* Invoke the Web-Browser *)\n\t\t\tIF openBrowser THEN BWs.InvokeWebBrowser END;", "", module)
        source = checked(source, "END Start;\n", """END Start;

PROCEDURE Stop*;
BEGIN
  O3bbStartup.Shutdown;
  IF pm # NIL THEN pm.Close; pm := NIL END;
  IF db # NIL THEN db.Close; db := NIL END
END Stop;

PROCEDURE Run*(seconds: INTEGER);
  VAR deadline: LONGINT;
BEGIN
  ASSERT(seconds >= 0,20);
  deadline := O3hostUtil.clock.Ticks() + LONG(seconds) * 1000;
  WHILE (BWs.action # NIL) & ((seconds = 0) OR (O3hostUtil.clock.Ticks() < deadline)) DO
    BWs.Cycle;
    JL.Thread.sleep(BWs.action.cycle)
  END;
  Stop;
RESCUE (x)
  Stop; IF ~(x IS JL.InterruptedException) THEN THROW(x) END
END Run;
""", module)
        start = source.index("    VAR deadline: LONGINT;", source.index("PROCEDURE ServeFor*"))
        end = source.index("    END ServeFor;", start)
        source = source[:start] + "BEGIN Start; Run(seconds)\n" + source[end:]
        source = checked(source, "\topenBrowser := TRUE;\n", "\topenBrowser := FALSE;\n", module)
        source = checked(source, "\tLog.log.level := Log.warn;\n", "", module)
        start = source.index("\tIF BConfig.developer THEN")
        source = source[:start] + "END AppStartup.\n"
    if module == "O3baseStrings":
        # HexValid guarantees the alternatives, but GPCP cannot prove that
        # across the call. Explicitly reject the unreachable invalid digit.
        old = 'ELSIF (s[i] >= "a") & (s[i] <= "f") THEN d := ORD(s[i]) - ORD("a") + 10\n\t\t\t\tEND;'
        new = old.replace("\n\t\t\t\tEND;", "\n\t\t\t\tELSE RETURN 0\n\t\t\t\tEND;")
        if source.count(old) != 1:
            raise ValueError("O3baseStrings HexToInt source changed; review JVM adaptation")
        source = source.replace(old, new)
        # The signed minimum hex magnitude is 80000000H, not 7FFFFFF8H.
        source = checked(source, "(val = MAX(INTEGER) DIV 16) & (d = 8)", "(val = MAX(INTEGER) DIV 16 + 1) & (d = 0)", module)
    if module == "O3baseSets":
        source = checked(source, "set := set + arr[i] END", "set := set + arr[i]$ END", module)
    if module == "O3baseMappers":
        source = checked(source, "0DX + 0AX", r'!"\r\n"', module)
    if module == "O3baseObjects":
        source = checked(source, 'ss + " # " + xs', 'ss$ + " # " + xs$', module)
    if module == "O3baseObjects2":
        source = checked(source, ' + db.desc.arr[i]);', ' + db.desc.arr[i]$);', module)
    if module == "O3baseObjects3":
        source = checked(source, "sr.Read(0,obj); sr.Clear;\n\t", "obj := NIL; sr.Read(0,obj); sr.Clear;\n\t", module)
        source = checked(source, "THEN sr.Read(0,obj); sr.Clear; RETURN", "THEN obj := NIL; sr.Read(0,obj); sr.Clear; RETURN", module)
    if module == "O3baseWebHttp":
        source = checked(source, "WrLatin1(wr,22X + p.value + 22X)", 'WrLatin1(wr,!"\\u0022"); WrLatin1(wr,p.value); WrLatin1(wr,!"\\u0022")', module)
        source = checked(source, "(* using an shorter alias *)\n\t\t\tLOOP", "(* using an shorter alias *)\n\t\t\tres := Scanners.paNoMatch; end := -1;\n\t\t\tLOOP", module)
        source = checked(source, "ASSERT(rd # NIL,20);\n\t\tREPEAT\n\t\t\ti := 0; rd.Char(ch);", "ASSERT(rd # NIL,20); val := NIL;\n\t\tREPEAT\n\t\t\ti := 0; rd.Char(ch);", module)
    if module == "O3baseWebElements":
        old = "' ' + name + '=' + 22X"
        if source.count(old) != 5:
            raise ValueError(module + ": compatibility source changed")
        source = source.replace(old, r'!" " + name + !"=\u0022"')
        source = checked(source, " + name + 22X)", r' + name + !"\u0022")', module)
        source = checked(source, " + num + 22X)", r' + num + !"\u0022")', module)
        source = checked(source, "BEGIN\t(* NextPart *)", "BEGIN\t(* NextPart *)\n\t\t\tccForm := Texts.ccTransparent;", module)
    if module == "O3baseWebElements2":
        for old, new in (
            (" + d.head.link.shortcuticon.val +", " + d.head.link.shortcuticon.val$ +"),
            ("'<div id=' + 22X + fb.id.val", "'<div id=\"' + fb.id.val$"),
            ("'<div id=' + 22X + idPrefix", "'<div id=\"' + idPrefix"),
            ("'<input type=\"hidden\" name=' + 22X + idPrefix + 22X", "'<input type=\"hidden\" name=\"' + idPrefix + '\"'"),
            ("valueOrString + n.value;", "valueOrString + n.value$;"),
            ("valueOrString + n.string;", "valueOrString + n.string$;"),
            (' + s.queryValues[i] + " not present"', ' + s.queryValues[i]$ + " not present"'),
        ):
            source = checked(source, old, new, module)
        source = checked(source, "ASSERT((strings # '') OR (values # ''),20);", "arr := NIL; arr2 := NIL; ASSERT((strings # '') OR (values # ''),20);", module)
    if module == "O3baseWebElements3":
        old = " + num.input.value.val"
        if source.count(old) != 4:
            raise ValueError(module + ": compatibility source changed")
        source = source.replace(old, old + "$")
    if module == "O3baseWebElements4":
        old = " + 22X"
        if source.count(old) != 11:
            raise ValueError(module + ": compatibility source changed: " + str(source.count(old)))
        source = source.replace(old, r' + !"\u0022"')
        source = checked(source, "BEGIN\n\t\trows := t.Rows();", "BEGIN\n\t\ttdVal := NIL; tdAttr := NIL; rows := t.Rows();", module)
    if module == "O3baseWebObj":
        source = checked(source, "IMPORT\n", "IMPORT\n\tO3baseFiles, O3baseLocale,\n", module)
        for old, new in (
            ('"invalid qualident: " + sp)', '"invalid qualident: " + sp$)'),
            ("'<input type=\"hidden\" name=' + 22X + idPrefix + 22X", "'<input type=\"hidden\" name=\"' + idPrefix + '\"'"),
            ('qOwner + " " + m.param[p] + " not found"', 'qOwner + " " + m.param[p]$ + " not found"'),
            ("'/' + m.param[p] + '/' + m.param[p + 1] + '/q'", "'/' + m.param[p]$ + '/' + m.param[p + 1]$ + '/q'"),
            ("'/' + m.param[p] + '/q'", "'/' + m.param[p]$ + '/q'"),
        ):
            source = checked(source, old, new, module)
        for old, new in (
            ("NEW(string); string.Init; RETURN string\n\t\t\tEND\n\t\tEND Simple;", "NEW(string); string.Init; RETURN string\n\t\t\tEND; RETURN NIL\n\t\tEND Simple;"),
            ("END;\n\t\tEND Check;", "END; RETURN FALSE\n\t\tEND Check;"),
            ("IF fields # '' THEN Sets.StrToArr(fields,", "arr := NIL; IF fields # '' THEN Sets.StrToArr(fields,"),
            ("t.ObjGet(row,obj);", "obj := NIL; t.ObjGet(row,obj);"),
            ("BEGIN\t\t(* ConEdit.Exec *)", "BEGIN\t\t(* ConEdit.Exec *)\n\t\tobj := NIL; bs := NIL;"),
        ):
            source = checked(source, old, new, module)
        for old, new, count in (
            ("ArrToStr(od.arr,sp);", "sp := NIL; ArrToStr(od.arr,sp);", 3),
            ("t.ObjGet(0,obj);", "obj := NIL; t.ObjGet(0,obj);", 2),
        ):
            if source.count(old) != count:
                raise ValueError(module + ": compatibility source changed: " + old)
            source = source.replace(old, new)
    if module == "O3stdObjects":
        # A HALT inside a WITH arm emits an unreachable GOTO without a JVM
        # stack map frame. Keep the trap in a separate procedure.
        source = checked(source, "PROCEDURE (VAR or : ObjReader) Read*",
                         "PROCEDURE UnsupportedNestedRecord;\nBEGIN HALT(126) END UnsupportedNestedRecord;\n\n"
                         "PROCEDURE (VAR or : ObjReader) Read*", module)
        source = checked(source, "|\tfield : Objects.Struct DO HALT(126);",
                         "|\tfield : Objects.Struct DO UnsupportedNestedRecord;", module)
        source = checked(source, '"invalid qualident: " + or.sp)', '"invalid qualident: " + or.sp$)', module)
        source = checked(source, " + or.names[0] +", " + or.names[0]$ +", module)
        source = checked(source, "list := Lists.New(NIL);\n\t\tDo(HReflect", "fields := NIL; list := Lists.New(NIL);\n\t\tDo(HReflect", module)
        source = checked(source, "WHILE (pm.fi # NIL) & (arr = NIL) DO", "arr := NIL; WHILE (pm.fi # NIL) & (arr = NIL) DO", module)
    if module == "O3stdSqlDb":
        source = checked(source, "END ValToSql;", """END ValToSql;

PROCEDURE ValToSqlFor* (dbms, coltyp : INTEGER; VAR s : ARRAY OF CHAR);
BEGIN
  IF (dbms = HSqlDb.dbPostgres) & (coltyp = HSqlDb.typBool) & (s # "") THEN
    ASSERT(Strings.BoolValid(s),20);
    IF Strings.Bool(s) THEN s := "TRUE" ELSE s := "FALSE" END
  ELSE
    ValToSql(coltyp,s,dbms = HSqlDb.dbMySql)
  END
END ValToSqlFor;""", module)
        source = checked(source, "endOfLine, names, backslashEscape : BOOLEAN;",
                         "endOfLine, names : BOOLEAN; dbms : INTEGER;", module)
        source = checked(source, "IF con.Dbms() = HSqlDb.dbMySql THEN backslashEscape := TRUE ELSE backslashEscape := FALSE END;",
                         "dbms := con.Dbms();", module)
        source = checked(source, "ValToSql(columns[i].typ,sp,backslashEscape);",
                         "ValToSqlFor(dbms,columns[i].typ,sp);", module)
        old = " + 27X"
        if source.count(old) != 6:
            raise ValueError(module + ": compatibility source changed: " + str(source.count(old)))
        source = source.replace(old, r' + !"\u0027"')
        for old, new in (
            ("IF rs # NIL THEN rs.ReadNext(arr); rs.Clear END;", "arr := NIL; IF rs # NIL THEN rs.ReadNext(arr); rs.Clear END;"),
            ('rs := con.Exec(HSqlDb.ctForwardOnly,"select * from " + tab);', 'arr := NIL; rs := con.Exec(HSqlDb.ctForwardOnly,"select * from " + tab);'),
            ("NEW(stmt,65536);", "NEW(stmt,65536); names := FALSE; columns := NIL; len := 0;"),
        ):
            source = checked(source, old, new, module)
    if module == "O3stdSqlObj":
        # Two long movie fields can exceed MySQL's maximum row width on
        # utf8mb4 if both are emitted as VARCHAR(8000).
        source = checked(source, 'o : Objects2.String DO colspec := "varchar(8000)"',
                         'o : Objects2.String DO\n'
                         '\t\t\tIF dbms IN {HSqlDb.dbMySql,HSqlDb.dbPostgres} THEN colspec := "text"\n'
                         '\t\t\tELSE colspec := "varchar(8000)" END', module)
        source = checked(source, 'o : Objects2.Stamp DO colspec := "datetime"',
                         'o : Objects2.Stamp DO\n'
                         '\t\t\tIF dbms = HSqlDb.dbMySql THEN colspec := "datetime(3)"\n'
                         '\t\t\tELSIF dbms IN {HSqlDb.dbH2,HSqlDb.dbPostgres} THEN colspec := "timestamp(3)"\n'
                         '\t\t\tELSE colspec := "datetime" END', module)
        source = checked(source, 'o : Objects2.Real DO colspec := "double"',
                         'o : Objects2.Real DO\n'
                         '\t\t\tIF dbms = HSqlDb.dbPostgres THEN colspec := "double precision"\n'
                         '\t\t\tELSE colspec := "double" END', module)
        source = checked(source, 'HSqlDb.dbMySql : colspec := "longblob"',
                         'HSqlDb.dbMySql : colspec := "longblob"\n'
                         '\t\t\t\t| HSqlDb.dbPostgres : colspec := "bytea"', module)
        source = checked(source, 'HSqlDb.dbMsSql : colspec := colspec + " identity"',
                         'HSqlDb.dbMsSql : colspec := colspec + " identity"\n'
                         '\t\t\t\t\t\t\t| HSqlDb.dbH2, HSqlDb.dbPostgres : colspec := colspec + " generated by default as identity"', module)
        source = checked(source, 'HSqlDb.dbMySql : sql := sql + " limit " + num + ", " + num2',
                         'HSqlDb.dbMySql : sql := sql + " limit " + num + ", " + num2\n'
                         '\t\t\t| HSqlDb.dbH2, HSqlDb.dbPostgres : sql := sql + " limit " + num2$ + " offset " + num$', module)
        source = checked(source, 'first := TRUE; sm.stmt^ := "alter table " + m.table + " add (";',
                         'first := TRUE;\n'
                         '\t\t\t\tIF dbms = HSqlDb.dbPostgres THEN sm.stmt^ := "alter table " + m.table + " "\n'
                         '\t\t\t\tELSE sm.stmt^ := "alter table " + m.table + " add (" END;', module)
        old = 'IF first THEN first := FALSE ELSE Types.SpAppend(sm.stmt,", ") END;'
        source = checked(source, old + '\n\t\t\t\t\t\t\tTypes.SpAppend(sm.stmt,m.arr[i].column + " " + colspec);',
                         old + '\n\t\t\t\t\t\t\tIF dbms = HSqlDb.dbPostgres THEN Types.SpAppend(sm.stmt,"add column ") END;'
                         '\n\t\t\t\t\t\t\tTypes.SpAppend(sm.stmt,m.arr[i].column + " " + colspec);', module)
        source = checked(source, '\t\t\t\t\tTypes.SpAppend(sm.stmt,")");\n\t\t\t\t\tsm.con.ExecN',
                         '\t\t\t\t\tIF dbms # HSqlDb.dbPostgres THEN Types.SpAppend(sm.stmt,")") END;'
                         '\n\t\t\t\t\tsm.con.ExecN', module)
        for old, new in (
            ("first, bsEsc : BOOLEAN;", "first : BOOLEAN; dbms : INTEGER;"),
            ("IF sm.con.Dbms() = HSqlDb.dbMySql THEN bsEsc := TRUE ELSE bsEsc := FALSE END;", "dbms := sm.con.Dbms();"),
            ("SSqlDb.ValToSql(m.arr[i].typ,sm.sp,bsEsc)", "SSqlDb.ValToSqlFor(dbms,m.arr[i].typ,sm.sp)"),
        ):
            if source.count(old) != 2:
                raise ValueError(module + ": compatibility source changed: " + old)
            source = source.replace(old,new)
        source = checked(source, "sql := ''; fi := filter;", "sql := ''; fi := filter;\n"
                         "\t\tdbms := pm.sm.con.Dbms();", module)
        source = checked(source, 'Sql(m.arr[m.FieldIndex(fi.field)].column,"like \'%" + fi.pattern + "%\'");',
                         's := "%" + fi.pattern$ + "%"; SSqlDb.ValToSqlFor(dbms,HSqlDb.typString,s);\n'
                         '\t\t\t\tSql(m.arr[m.FieldIndex(fi.field)].column,"like " + s$);', module)
        source = checked(source, "fi.obj.StrGet(s); SSqlDb.ValToSql(m.arr[i].typ,s,FALSE);",
                         "fi.obj.StrGet(s); SSqlDb.ValToSqlFor(dbms,m.arr[i].typ,s);", module)
        source = checked(source, "s := fi.val$; SSqlDb.ValToSql(m.arr[i].typ,s,FALSE);",
                         "s := fi.val$; SSqlDb.ValToSqlFor(dbms,m.arr[i].typ,s);", module)
        source = checked(source, "op, num, num2 : ARRAY 32 OF CHAR;", "op, num, num2 : ARRAY 32 OF CHAR; dbms : INTEGER;", module)
        old = " + 27X"
        if source.count(old) != 4:
            raise ValueError(module + ": compatibility source changed: " + str(source.count(old)))
        source = source.replace(old, r' + !"\u0027"')
        old = "rs.ReadNext(arr); rs.Clear;"
        if source.count(old) != 2:
            raise ValueError(module + ": compatibility source changed")
        source = source.replace(old, "arr := NIL; " + old)
        source = checked(source, "THEN sr.Read(0,obj); sr.Clear; RETURN obj END", "THEN obj := NIL; sr.Read(0,obj); sr.Clear; RETURN obj END", module)
    if module == "O3stdWebServer":
        old = " + 22X"
        if source.count(old) != 2:
            raise ValueError(module + ": compatibility source changed: " + str(source.count(old)))
        source = source.replace(old, r' + !"\u0022"')
        source = checked(source, "RETURN FALSE\n\tEND ServletAuth;", "keys := {}; data := NIL; RETURN FALSE\n\tEND ServletAuth;", module)
    if module == "O3stdWebElements":
        source = checked(source, "IMPORT\n", "IMPORT\n\tO3baseWebHttp,\n", module)
        source = checked(source, "IF ~c.cache THEN c.fields := NIL END;", "fields := NIL; IF ~c.cache THEN c.fields := NIL END;", module)
    if module == "O3stdObjects2":
        old = " + 27X"
        if source.count(old) != 16:
            raise ValueError(module + ": compatibility source changed: " + str(source.count(old)))
        source = source.replace(old, r' + !"\u0027"')
        source = checked(source, "IF sr # NIL THEN sr.Read(0,obj); sr.Clear END;", "obj := NIL; IF sr # NIL THEN sr.Read(0,obj); sr.Clear END;", module)
        source = checked(source, "field := ''; head := NIL;", "field := ''; head := NIL; arr := NIL;", module)
    if module == "O3stdWebUser":
        source = checked(source, "IMPORT\n", "IMPORT\n\tO3baseWebHttp,\n", module)
        source = checked(source, '\ttnKeys* = "o3_keys";', '\ttnKeys* = "o3_keys";\n\th2KeysValue = "value_col";', module)
        source = checked(source, "IF qualident = qUserRole THEN",
                         'IF (qualident = qKeys) & (sm.con.Dbms() = HSqlDb.dbH2) THEN\n'
                         '\t\t\t\tm.ColumnSet("value",h2KeysValue);\n'
                         '\t\t\tEND;\n\t\t\tIF qualident = qUserRole THEN', module)
        source = checked(source, "stmt : ARRAY 1024 OF CHAR; rs : HSqlDb.ResultSet; sa : Types.StrArr;",
                         "stmt : ARRAY 1024 OF CHAR; rs : HSqlDb.ResultSet; sa : Types.StrArr;\n"
                         "\t\tcon : HSqlDb.Connection; keyColumn : ARRAY 16 OF CHAR;", module)
        source = checked(source, 'stmt := "select k.value from " + tnKeys',
                         'con := u.om.pm(SSqlObj.PersistenceManager).sm.con;\n'
                         '\t\t\tIF con.Dbms() = HSqlDb.dbH2 THEN keyColumn := h2KeysValue ELSE keyColumn := "value" END;\n'
                         '\t\t\tstmt := "select k." + keyColumn$ + " from " + tnKeys', module)
        source = checked(source, 'rs := u.om.pm(SSqlObj.PersistenceManager).sm.con.Exec(HSqlDb.ctForwardOnly,stmt);',
                         'rs := con.Exec(HSqlDb.ctForwardOnly,stmt);', module)
        source = checked(source, "Servlet = POINTER TO RECORD (Ws.Servlet)", "Servlet* = POINTER TO RECORD (Ws.Servlet)", module)
        source = checked(source, " + 27X + servletQualident + 27X", r' + !"\u0027" + servletQualident + !"\u0027"', module)
        if source.count(" + m.param[3]") != 3:
            raise ValueError(module + ": compatibility source changed")
        source = source.replace(" + m.param[3]", " + m.param[3]$")
        source = checked(source, " + m.param[4] + '/q'", " + m.param[4]$ + '/q'", module)
        if source.count("sr.Read(0,obj);") != 4:
            raise ValueError(module + ": compatibility source changed")
        source = source.replace("sr.Read(0,obj);", "obj := NIL; sr.Read(0,obj);")
        source = checked(source, "keys := {};\n\t\tIF (u.om.pm", "keys := {}; sa := NIL;\n\t\tIF (u.om.pm", module)
        source = checked(source, "keys := {}; data := NIL;", "keys := {}; data := NIL; user := NIL;", module)
        source = checked(source, 'Sets.StrToArr(str,";",arr);', 'arr := NIL; Sets.StrToArr(str,";",arr);', module)
    if module == "AppMovies":
        source = checked(source, "IMPORT\n", "IMPORT\n\tO3baseDates, O3baseTypes, O3baseWebHttp, O3hostSqlDb,\n", module)
        source = checked(source, "m.TableSet(tabnam);\n",
                         'm.TableSet(tabnam);\n'
                         '\t\t\tIF (qualident = qMovie) & (sm.con.Dbms() = O3hostSqlDb.dbH2) THEN\n'
                         '\t\t\t\tm.ColumnSet("year","year_col");\n'
                         '\t\t\tEND;\n', module)
        source = checked(source, "Servlet = POINTER TO LIMITED RECORD", "Servlet* = POINTER TO LIMITED RECORD", module)
        source = checked(source, "(s : Servlet) Info (", "(s : Servlet) Info* (", module)
        source = checked(source, "(s : Servlet) Do (", "(s : Servlet) Do* (", module)
        source = checked(source, "THEN sr.Read(0,obj); sr.Clear; RETURN obj(Genre)", "THEN obj := NIL; sr.Read(0,obj); sr.Clear; RETURN obj(Genre)", module)
    if module == "O3appDocs":
        source = checked(source, "IMPORT\n", "IMPORT\n\tO3baseTypes, O3hostSqlDb,\n", module)
        source = checked(source, "FOR i := 0 TO sr.Len() - 1 DO sr.Read(i,obj);", "obj := NIL; FOR i := 0 TO sr.Len() - 1 DO sr.Read(i,obj);", module)
    if module == "O3appPivots":
        source = checked(source, "VAR i : INTEGER;\n\tBEGIN\n\t\tASSERT(level >= 0,20);", "VAR i, count : INTEGER;\n\tBEGIN\n\t\tASSERT(level >= 0,20);", module)
        source = checked(source, "IF LEN(la.sub) - Types.ArrCountNil(la.sub) > 1 THEN", "count := 0; FOR i := 0 TO LEN(la.sub)-1 DO IF la.sub[i] # NIL THEN INC(count) END END;\n\t\t\t\t\tIF count > 1 THEN", module)
        source = checked(source, 'td.string.val + " / " + top[i].label', 'td.string.val$ + " / " + top[i].label', module)
        source = checked(source, "IF side # NIL THEN NEW(sarr,LEN(side)) END;", "sarr := NIL; tarr := NIL; IF side # NIL THEN NEW(sarr,LEN(side)) END;", module)
    if module == "O3stdLog":
        # GPCP has no module CLOSE section. The JVM launcher must call
        # the already exported LogfileStop explicitly at shutdown.
        source = checked(source, "CLOSE\n\tLogfileStop\nEND O3stdLog.", "END O3stdLog.", module)
        source = checked(source, "IF o.list = NIL THEN NEW(mn);", "mn := NIL; IF o.list = NIL THEN NEW(mn);", module)
    if module == "O3stdWebServlets":
        source = checked(source, "IMPORT\n", "IMPORT\n\tO3baseWebUtil,\n", module)
        # Named pointer types preserve read-only pointer fields with mutable
        # referents, which GPCP rejects for an inline anonymous record.
        import re
        for field, name in (("info", "InfoContainer"), ("mt", "MaintenanceContainer"), ("log", "LogContainer")):
            pattern = r"\t" + field + r"- : POINTER TO RECORD \(SWe.Container\)[^\n]*\n.*?\n\t\tEND;"
            matches = list(re.finditer(pattern, source, flags=re.S))
            if len(matches) != 1:
                raise ValueError(module + ": compatibility source changed: " + field)
            original = matches[0].group()
            declaration = original.replace(field + "- :", name + "* =", 1)
            source = checked(source, original, "\t\t" + field + "- : " + name + ";", module)
            source = checked(source, "TYPE\n", "TYPE\n" + declaration + "\n", module)
        for idx in ("1", "2", "i"):
            old = " + m.param[" + idx + "]"
            if source.count(old) != (2 if idx == "i" else 1):
                raise ValueError(module + ": compatibility source changed")
            source = source.replace(old, old + "$")
        source = checked(source, "IF s.h.nav # NIL THEN navSkip :=", "navSkip := FALSE; IF s.h.nav # NIL THEN navSkip :=", module)
    if module == "O3stdWebSql":
        source = checked(source, "IMPORT\n", "IMPORT\n\tO3baseWebHttp, O3baseWebUtil,\n", module)
        original = "\t\tb- : POINTER TO RECORD (SWe.Container)\n\t\t\tquery* : We3.Text;\n\t\t\texec* : We2.Submit;\n\t\t\ttab* : Table;\n\t\tEND"
        declaration = original.replace("b- :", "BrowserContainer* =", 1) + ";"
        source = checked(source, original, "\t\tb- : BrowserContainer", module)
        source = checked(source, "\tServlet* = POINTER", declaration + "\n\tServlet* = POINTER", module)
        source = checked(source, " + m.param[2]);", " + m.param[2]$);", module)
        if source.count(" + arr[i]") != 2:
            raise ValueError(module + ": compatibility source changed")
        source = source.replace(" + arr[i]", " + arr[i]$")
    if module == "O3stdWebUtil":
        # Explicit transitive types prevent a wrong JVM field descriptor
        # for FileInfo.modified (O3baseDates.Stamp).
        source = checked(source, "IMPORT\n", "IMPORT\n\tO3baseDates,\n", module)
    return source


def checked(source, old, new, module):
    if source.count(old) != 1:
        raise ValueError(module + ": compatibility source changed")
    return source.replace(old, new)
