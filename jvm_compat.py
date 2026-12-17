"""Narrow, checked source adaptations for GPCP; native ODCs stay authoritative."""

def adapt(module, source):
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
        source = checked(source, '"invalid qualident: " + or.sp)', '"invalid qualident: " + or.sp$)', module)
        source = checked(source, " + or.names[0] +", " + or.names[0]$ +", module)
        source = checked(source, "list := Lists.New(NIL);\n\t\tDo(HReflect", "fields := NIL; list := Lists.New(NIL);\n\t\tDo(HReflect", module)
        source = checked(source, "WHILE (pm.fi # NIL) & (arr = NIL) DO", "arr := NIL; WHILE (pm.fi # NIL) & (arr = NIL) DO", module)
    if module == "O3stdSqlDb":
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
    return source


def checked(source, old, new, module):
    if source.count(old) != 1:
        raise ValueError(module + ": compatibility source changed")
    return source.replace(old, new)
