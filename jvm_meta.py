"""Generate CP reflection metadata from GPCP's exported symbol browser.
Only exported fields are exposed; JVM access flags alone are insufficient.
"""
import re
import subprocess

PRIMITIVES = dict(zip(
    "BOOLEAN SHORTCHAR CHAR BYTE SHORTINT INTEGER LONGINT SHORTREAL REAL SET".split(),
    range(1, 11)))
PRIMITIVES.update(ANYPTR=13, ANYREC=12)
DECL = re.compile(r"^  ([\w$]+)[*-] = (.*)$")
FIELD = re.compile(r"^\s+([\w$]+)([*-])\s*:\s*(.*?)\s*;?$")
RECORD = re.compile(r"(POINTER TO )?(?:(ABSTRACT|LIMITED|EXTENSIBLE) )?RECORD(?: \(([^)]+)\))?$")
ARRAY = re.compile(r"(POINTER TO )?ARRAY(?: \d+)? OF (.+)$")
# Only standalone exported CP procedures, never methods/Java-only members.
PROCEDURE = re.compile(r"^PROCEDURE (\w+)\*\(([^)]*)\)([^;\n]*);", re.M)


def parse(module, source, props, classes):
    def qualify(name):
        return name if name in PRIMITIVES or "." in name else module + "." + name

    def describe(q, expr):
        expr = expr.rstrip(";").strip()
        rec = RECORD.fullmatch(expr)
        arr = ARRAY.fullmatch(expr)
        if rec:
            pointer, attr, base = rec.groups()
            props["K." + q] = "13" if pointer else "12"
            props["R." + q] = "1"
            if base:
                props["B." + q] = qualify(base)
            jclass = "CP." + module + "." + module + "_" + q.split(".")[-1]
            if jclass in classes:
                props["J." + jclass] = q
                if attr not in ("ABSTRACT", "LIMITED"):
                    props["N." + q] = jclass
            return True
        if arr:
            pointer, element = arr.groups()
            if pointer:
                props["K." + q] = "13"
                base = q + "$array"
                props["E." + q] = base
                describe(base, expr[len("POINTER TO "):])
            else:
                props["K." + q] = "11"
                if ARRAY.fullmatch(element):
                    sub = q + "$element"
                    props["E." + q] = sub
                    describe(sub, element)
                else:
                    props["E." + q] = qualify(element)
        elif expr.startswith("POINTER TO "):
            props["K." + q] = "13"
            props["E." + q] = qualify(expr[len("POINTER TO "):])
        elif re.fullmatch(r"[\w$.]+", expr):
            props["A." + q] = qualify(expr)
        return False

    props["M." + module] = "1"
    for proc in PROCEDURE.finditer(source):
        name, params, result = proc.groups()
        q = module + "." + name
        signature = []
        supported = not result.strip()
        for param in params.split(";") if params.strip() else ():
            match = re.fullmatch(r"\s*(?:(IN|VAR|OUT)\s+)?\w+\s*:\s*(.*?)\s*", param, re.S)
            if not match or match[1] in ("VAR", "OUT"):
                supported = False
                break
            typ = " ".join(match[2].split())
            signature.append("CHAR_ARRAY" if typ == "ARRAY OF CHAR" else qualify(typ))
        props["P." + q] = ",".join(signature) if supported else "!"
        if supported and not signature:
            props["C." + q] = module

    section = None
    current = None
    names = []
    for line in source.splitlines():
        if line and not line.startswith(" "):
            section = line
        if section == "VAR" and (field := FIELD.fullmatch(line)):
            name, visibility, typ = field.groups()
            q = qualify(name)
            props["G." + q] = qualify(typ)
            if visibility == "-":
                props["V." + q] = "1"
        if section != "TYPE":
            continue
        decl = DECL.match(line)
        if decl:
            name, expr = decl.groups()
            current = qualify(name)
            names = []
            if not describe(current, expr):
                current = None
        elif current and line.strip() == "END;":
            props["L." + current] = ",".join(names)
            current = None
        elif current and (field := FIELD.match(line)):
            name, visibility, typ = field.groups()
            names.append(name)
            props["F." + current + "." + name] = qualify(typ.rstrip(";"))
            if visibility == "-":
                props["V." + current + "." + name] = "1"


def generate(work, gpcp, env, modules):
    props = {"K." + k: str(v) for k, v in PRIMITIVES.items()}
    classes = {p.relative_to(work).as_posix()[:-6].replace("/", ".")
               for p in work.rglob("*.class")}
    for module in modules:
        subprocess.run(["java", "-DCPSYM=" + env["CPSYM"], "-jar",
                        str(gpcp / "jars" / "browse.jar"), "-verbatim", "-file",
                        module], cwd=work, env=env, check=True,
                       stdout=subprocess.DEVNULL)
        parse(module, (work / (module + ".bro")).read_text(errors="replace"),
              props, classes)
    (work / "bbmeta.properties").write_text(
        "".join(f"{key}={value}\n" for key, value in sorted(props.items())),
        encoding="ascii")
