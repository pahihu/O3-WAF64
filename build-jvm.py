#!/usr/bin/env python3
"""Stage O3-WAF sources and compile the current headless JVM milestone."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import shutil
import zipfile

from odc_source import read
from jvm_compat import adapt

ROOT = Path(__file__).resolve().parent
SHARED = ("O3base", "O3host", "O3std", "O3app", "App")
# Common host adapters are inventoried, not compiled until replaced/ported.
COMMON = ("Config", "HostReflect", "Meta", "Startup", "WebClient",
          "WebDispatcher", "WebServer", "HostSqlDbOdbc")
OVERLAYS = ("BlackBoxJVM", "O3bbJVM")
IDENT = re.compile(r"[A-Za-z][A-Za-z0-9_]*")


def lex(source):
    """Yield (kind, text); CP comments nest and quoted literals are opaque."""
    i = 0
    while i < len(source):
        start = i
        if source.startswith("(*", i):
            i += 2
            depth = 1
            while depth and i < len(source):
                if source.startswith("(*", i):
                    depth += 1
                    i += 2
                elif source.startswith("*)", i):
                    depth -= 1
                    i += 2
                else:
                    i += 1
            if depth:
                raise ValueError("unclosed comment")
            yield "comment", source[start:i]
        elif source.startswith('!"', i):
            i += 2
            while i < len(source) and source[i] != '"':
                i += 2 if source[i] == "\\" else 1
            if i >= len(source):
                raise ValueError("unclosed escaped literal")
            i += 1
            yield "escaped", source[start:i]
        elif source[i] in "\"'":
            quote = source[i]
            i += 1
            while i < len(source) and source[i] != quote:
                i += 1
            if i == len(source):
                raise ValueError("unclosed literal")
            i += 1
            yield "literal", source[start:i]
        else:
            match = IDENT.match(source, i)
            if match:
                i = match.end()
                yield "ident", match.group()
            else:
                i += 1
                yield "other", source[start:i]


def header(source):
    tokens = [s for kind, s in lex(source)
              if kind != "comment" and not s.isspace()]
    # Module header, optionally with foreign/system module annotation.
    if len(tokens) < 3 or tokens[0] != "MODULE":
        raise ValueError("missing MODULE header")
    name = tokens[1]
    if not IDENT.fullmatch(name):
        raise ValueError("invalid module name")
    end = tokens.index(";")
    imports = []
    if tokens[end + 1:end + 2] == ["IMPORT"]:
        end += 2
        stop = tokens.index(";", end)
        clause = "".join(tokens[end:stop])
        for item in clause.split(","):
            imported = item.split(":=")[-1]
            if not IDENT.fullmatch(imported):
                raise ValueError("unsupported IMPORT item: " + item)
            imports.append(imported)
    return name, imports


def compiler_ascii(source):
    """GPCP's scanner reads bytes, not UTF-8 code points. Preserve literal
    values using its supported ! escaped-string syntax; leave UTF-8 source
    unchanged in the separate export tree. Non-ASCII comments are immaterial.
    """
    parts = []
    for kind, token in lex(source):
        if token.isascii():
            parts.append(token)
        elif kind == "comment":
            parts.append("".join(c if c.isascii() else " " for c in token))
        elif kind == "literal":
            value = token[1:-1]
            escaped = []
            for ch in value:
                if ord(ch) > 0xffff:
                    raise ValueError("non-BMP character in CP literal")
                if not ch.isascii():
                    escaped.append("\\u%04X" % ord(ch))
                elif ch in '\\"':
                    escaped.append("\\" + ch)
                else:
                    escaped.append(ch)
            parts.append('!"' + "".join(escaped) + '"')
        else:
            raise ValueError("non-ASCII character outside comment or literal")
    return "".join(parts)


def inventory(root=ROOT):
    modules = {}
    def add(path, replace=False):
        if path.suffix.lower() == ".odc":
            source = read(path, allow_trailing_nul=True)
        else:
            source = path.read_text(encoding="utf-8-sig")
        name, imports = header(source)
        if name in modules and not replace:
            raise ValueError("duplicate module: " + name)
        modules[name] = (path, source, imports)

    for subsystem in SHARED:
        for path in sorted((root / subsystem / "Mod").glob("*.odc")):
            add(path)
    for name in COMMON:
        add(root / "O3bbCommon" / "Mod" / (name + ".odc"))
    for subsystem in OVERLAYS:
        for path in sorted((root / subsystem / "Mod").glob("*.cp")):
            add(path, replace=True)
    return modules


def order(modules, roots, external=()):
    result, visiting, done = [], set(), set(external)
    def visit(name):
        if name in done:
            return
        if name in visiting:
            raise ValueError("cyclic import: " + name)
        if name not in modules:
            raise ValueError("missing module: " + name)
        visiting.add(name)
        for dependency in modules[name][2]:
            visit(dependency)
        visiting.remove(name)
        done.add(name)
        result.append(name)
    for name in roots:
        visit(name)
    return result


def stage_sources(modules, output):
    utf8 = output / "utf8"
    utf8.mkdir(parents=True, exist_ok=True)
    for name, (_, source, _) in modules.items():
        (utf8 / (name + ".cp")).write_text(source, encoding="utf-8")
    graph = {name: {"path": str(path.relative_to(ROOT)), "imports": deps}
             for name, (path, _, deps) in sorted(modules.items())}
    missing = sorted({dep for _, _, deps in modules.values()
                      for dep in deps if dep not in modules})
    (output / "dependencies.json").write_text(
        json.dumps({"modules": graph, "external_or_missing": missing},
                   indent=2) + "\n", encoding="utf-8")


def prepare_compiler(gpcp, output, env):
    """Build the JVM emitter fixes without changing the GPCP checkout."""
    compiler = gpcp / "jars" / "gpcp.jar"
    srcdir = gpcp / "sources" / "gpcp"
    patchdir = output / "compiler"
    patchdir.mkdir()
    classdir = patchdir / "classes"
    classdir.mkdir()
    syms = os.pathsep.join(map(str, (srcdir, gpcp / "symfiles",
                                    gpcp / "symfiles" / "JvmSystem")))
    def replace_one(source, old, new, name):
        if source.count(new) == 1 and old not in source:
            return source
        if source.count(old) != 1:
            raise ValueError("GPCP " + name + " source changed; review compiler patch")
        return source.replace(old, new)
    patched_modules = ("JavaUtil", "AsmHelpers", "AsmFrames", "AsmUtil")
    for name in patched_modules:
        source = (srcdir / (name + ".cp")).read_bytes()
        nl = b"\r\n" if b"\r\n" in source else b"\n"
        if name == "JavaUtil":
            source = replace_one(source, b"boxTp[ Ty.anyPtr ] := NIL;",
                                 b"boxTp[ Ty.anyPtr ] := Ty.mkArrayOf( Blt.anyPtr );", name)
            # A local activation record has its concrete XHR subtype, not
            # the static-link base class, across array-allocation frames.
            source = replace_one(source, b"jf.AloadLocal( pTp.argN, xhrPtr );" + nl,
                                 b"jf.AloadLocal( pTp.argN, scp.xhrType );" + nl, name)
        elif name == "AsmUtil":
            # Array field initialization emits branches after the superclass
            # constructor. Those frames must include the receiver in slot 0.
            old = b"emtr.mthFrame := Frm.SigFrame( sg, emtr.procNam, NIL );"
            new = b"emtr.mthFrame := Frm.SigFrame( sg, emtr.procNam, rec.xName );"
            start = source.index(b"PROCEDURE (emtr : AsmEmitter)RecMakeInit*")
            end = source.index(b"END RecMakeInit;", start)
            source = source[:start] + replace_one(source[start:end], old, new, name) + source[end:]
        else:
            # Base-type ANYPTR/ANYREC are JVM references, not TOP slots.
            # Preserve the source's native line-ending convention.
            for lhs in (("elem.dclTp", "newFE.dclTp") if name == "AsmFrames" else ("rslt",)):
                old = b"| Ty.anyRec .. Ty.sStrN :" + nl + b"          " + lhs.encode() + b" := ASM.Opcodes.TOP;"
                new = (b"| Ty.anyRec, Ty.anyPtr :" + nl + b"          " + lhs.encode()
                       + b" := MKSTR( type.xName^ );" + nl + b"      | Ty.strN, Ty.sStrN :"
                       + nl + b"          " + lhs.encode() + b" := ASM.Opcodes.TOP;")
                source = replace_one(source, old, new, name)
        # Compile each implementation-only change against the original
        # symbols to avoid dependency key mismatches in the compiler sources.
        module_dir = patchdir / name
        module_dir.mkdir()
        (module_dir / (name + ".cp")).write_bytes(source)
        subprocess.run(["java", "-Djava.awt.headless=true", "-DCPSYM=" + syms,
                        "-jar", str(compiler), "-clsdir:" + str(classdir),
                        name + ".cp"], cwd=module_dir, env=env, check=True)
    classes = {p.relative_to(classdir).as_posix(): p
               for p in classdir.rglob("*.class")}
    for name in patched_modules:
        if f"CP/{name}/{name}.class" not in classes:
            raise RuntimeError(name + " compiler patch did not emit classes")
    jar = patchdir / "gpcp.jar"
    with zipfile.ZipFile(compiler) as original, zipfile.ZipFile(jar, "w") as out:
        for entry in original.infolist():
            if entry.filename not in classes:
                out.writestr(entry, original.read(entry))
        for name, path in classes.items():
            out.write(path, name, compress_type=zipfile.ZIP_DEFLATED)
    for dependency in ("cprts.jar", "asm-5.1.jar"):
        shutil.copyfile(gpcp / "jars" / dependency, patchdir / dependency)
    return jar


def compile_stage(modules, output, gpcp, stage, jdbc_driver=None):
    if not (gpcp / "jars" / "gpcp.jar").is_file():
        raise ValueError("gpcp-JVM checkout missing jars/gpcp.jar: " + str(gpcp))
    work = output / "classes"
    work.mkdir(parents=True, exist_ok=False)
    env = os.environ.copy()
    # Use the compiler's bundled baseline JVM symbols; no native BlackBox.
    env["JROOT"] = str(gpcp)
    env["CPSYM"] = os.pathsep.join(map(str, (
        work, gpcp / "symfiles", gpcp / "symfiles" / "JvmSystem")))
    modules = dict(modules)
    # The adaptations can introduce explicit imports required by GPCP.
    for module, (path, source, _) in list(modules.items()):
        source = adapt(module, source)
        modules[module] = (path, source, header(source)[1])
    compiler = gpcp / "jars" / "gpcp.jar"
    tests = ["FoundationSmoke"]
    if stage in ("base", "shared"):
        compiler = prepare_compiler(gpcp, output, env)
        tests.extend(("WebBaseSmoke", "AnyPtrSmoke", "HostUtilSmoke", "HostNetSmoke", "HostFilesSmoke"))
    if stage == "shared":
        tests.extend(("ServerSmoke", "DispatchSmoke", "ReflectSmoke", "AppReflectionSmoke", "InterpreterSmoke"))
        if jdbc_driver:
            tests.append("JdbcSmoke")
    for test_name in tests:
        test = ROOT / "Tests" / "JVM" / (test_name + ".cp")
        source = test.read_text(encoding="utf-8")
        name, deps = header(source)
        modules[name] = (test, source, deps)
    roots = tests + (["O3bbMovieDemo", "O3bbDispatcher", "O3bbCommand"] if stage == "shared" else [])
    if stage in ("base", "shared"):
        prefixes = ("O3base",) if stage == "base" else ("O3base", "O3host", "O3std", "O3app", "AppMovies")
        roots = sorted(n for n in modules if n.startswith(prefixes)) + roots
    compile_order = order(modules, roots, external=("CPmain", "Console", "SYSTEM", "java_lang", "java_util", "java_io", "java_net",
        "java_lang_reflect", "java_sql", "java_nio", "java_nio_channels", "java_nio_channels_spi", "java_security", "ProgArgs"))
    (output / "compile-order.txt").write_text(
        "\n".join(compile_order) + "\n", encoding="ascii")
    for module in compile_order:
        cp = work / (module + ".cp")
        cp.write_text(compiler_ascii(modules[module][1]), encoding="ascii")
        print("Compiling", module, flush=True)
        cmd = ["java", "-Djava.awt.headless=true",
               "-DCPSYM=" + env["CPSYM"], "-jar",
               str(compiler), cp.name]
        proc = subprocess.run(cmd, cwd=work, env=env)
        if proc.returncode or not (work / (module + ".cps")).is_file():
            listing = work / (module + ".lst")
            if listing.exists():
                print(listing.read_text(errors="replace"), file=sys.stderr)
            raise RuntimeError("GPCP failed: " + module)
    if stage in ("base", "shared"):
        from jvm_meta import generate
        generate(work, gpcp, env, compile_order)
    classpath = os.pathsep.join(map(str, (work, gpcp / "libs")))
    jdbc_classpath = classpath + os.pathsep + str(jdbc_driver) if jdbc_driver else classpath
    for name in tests:
        test_classpath = jdbc_classpath if name == "JdbcSmoke" else classpath
        cmd = ["java", "-Djava.awt.headless=true", "-Duser.timezone=Asia/Kolkata", "-cp", test_classpath,
               "CP." + name + "." + name]
        if name == "ServerSmoke":
            from jvm_http_test import run_http
            run_http(cmd, work, env)
            continue
        if name == "DispatchSmoke":
            from jvm_dispatch_test import run_dispatch
            run_dispatch(cmd, work, env)
            continue
        result = subprocess.run(cmd, cwd=work, env=env,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                text=True, timeout=30)
        print(result.stdout, end="")
        print(result.stderr, end="", file=sys.stderr)
        if name == "HostUtilSmoke":
            if "JVM stderr OK" not in result.stderr or "JVM stderr OK" in result.stdout:
                raise RuntimeError("HostUtilSmoke stderr routing failed")
        marker = {"FoundationSmoke": "O3 JVM foundation OK",
                  "WebBaseSmoke": "O3 JVM web base OK",
                  "AnyPtrSmoke": "GPCP ANYPTR boxing OK",
                  "HostUtilSmoke": "O3 JVM host utilities OK",
                  "HostNetSmoke": "O3 JVM nonblocking sockets OK",
                  "HostFilesSmoke": "O3 JVM random access files OK",
                  "ReflectSmoke": "O3 JVM reflection OK",
                  "AppReflectionSmoke": "O3 JVM original application reflection OK",
                  "InterpreterSmoke": "O3 JVM BlackBox command interpreter OK",
                  "JdbcSmoke": "O3 JVM JDBC metadata, Unicode, BLOBs, cursors and transactions OK"}[name]
        if result.returncode or marker not in result.stdout:
            raise RuntimeError(name + " failed")
    if stage == "shared":
        from jvm_command_test import run_command
        run_command(["java", "-Djava.awt.headless=true", "-cp", classpath,
                     "CP.O3bbCommand.O3bbCommand"], ROOT / "App", env)
        from jvm_movie_test import run_movie
        run_movie(["java", "-Djava.awt.headless=true", "-cp", classpath,
                   "CP.O3bbMovieDemo.O3bbMovieDemo"], ROOT / "App", env)
        if jdbc_driver:
            run_movie(["java", "-Djava.awt.headless=true", "-cp", jdbc_classpath,
                       "CP.O3bbMovieDemo.O3bbMovieDemo"], ROOT / "App", env, env["O3_WAF_TEST_JDBC_URL"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gpcp", type=Path, default=Path(os.environ.get(
        "JROOT", ROOT.parent / "gpcp-JVM")))
    parser.add_argument("--output", type=Path, default=ROOT / "Builds" / "jvm")
    parser.add_argument("--stage", choices=("extract", "smoke", "base", "shared"),
                        default="smoke")
    parser.add_argument("--jdbc-driver", type=Path,
                        help="run JDBC tests using this driver JAR and an empty disposable database")
    args = parser.parse_args()
    if args.jdbc_driver:
        args.jdbc_driver = args.jdbc_driver.resolve()
        if args.stage != "shared" or not args.jdbc_driver.is_file():
            parser.error("--jdbc-driver requires an existing driver JAR and --stage shared")
        if not all(os.environ.get(name) for name in ("O3_WAF_TEST_JDBC_URL", "O3_WAF_ADMIN_PASSWORD")):
            parser.error("set O3_WAF_TEST_JDBC_URL and O3_WAF_ADMIN_PASSWORD for the JDBC tests")
    output = args.output.resolve()
    # Never overwrite an earlier build or accidentally reuse stale class/sym files.
    output.mkdir(parents=True, exist_ok=False)
    modules = inventory()
    stage_sources(modules, output)
    print("Extracted", len(modules), "modules", flush=True)
    if args.stage != "extract":
        compile_stage(modules, output, args.gpcp.resolve(), args.stage, args.jdbc_driver)


if __name__ == "__main__":
    main()
