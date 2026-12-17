#!/usr/bin/env python3
"""Materialize one platform from the shared WAF source tree."""
import argparse
import os
from pathlib import Path
import shutil
import tempfile

ROOT = Path(__file__).resolve().parent
SUBS = ("O3base", "O3host", "O3std", "O3app", "O3bb", "App")
PLATFORMS = {"linux-amd64": "Linux", "windows-x64": "Windows"}

def install(destination, platform, source_only=False, tests=False):
    """Refuse existing WAF directories; never silently replace application data."""
    destination = Path(destination).resolve()
    exe = "BlackBoxInterp.exe" if platform == "windows-x64" else "blackboxInterpLinux"
    if not (destination / exe).is_file():
        raise ValueError(f"{destination}: missing {exe}; select a BBCP amd64 installation")
    existing = [s for s in SUBS if (destination / s).exists()]
    if existing:
        raise ValueError("Existing WAF directories: " + ", ".join(existing) +
            ". Move them aside first (back up App/Objects).")
    # Assemble a complete install on the destination filesystem, then publish
    # only these WAF directories. The selected O3bb overlay is never mixed.
    with tempfile.TemporaryDirectory(prefix=".waf-install-", dir=destination) as tmp:
        stage = Path(tmp)
        for sub in SUBS:
            if sub == "O3bb":
                shutil.copytree(ROOT / "O3bbCommon", stage / sub)
                shutil.copytree(ROOT / ("O3bb" + PLATFORMS[platform]), stage / sub,
                                dirs_exist_ok=True)
            else:
                shutil.copytree(ROOT / sub, stage / sub)
            if not source_only:
                shutil.copytree(ROOT / "Builds" / platform / sub, stage / sub,
                                dirs_exist_ok=True)
            else:
                for category in ("Code", "Sym"):
                    (stage / sub / category).mkdir()
        if tests:
            for name in ("HostCheck.odc", "DbTest.odc"):
                shutil.copy2(ROOT / "Tests" / name, stage / "O3bb" / "Mod")
        # No overwrite: check again before publishing.
        if any((destination / sub).exists() for sub in SUBS):
            raise ValueError("WAF directories appeared during staging; no install performed")
        published = []
        try:
            for sub in SUBS:
                (stage / sub).rename(destination / sub)
                published.append(sub)
        except OSError:
            for sub in reversed(published):
                (destination / sub).rename(stage / sub)
            raise
    print(f"Installed {platform} WAF in {destination}")
    if source_only or tests:
        print("Compile from this BlackBox root with:")
        print("  DevCompiler64.InitLogMarks")
        print("  DevCompiler64.CompileSubs O3base O3host O3std O3app O3bb App")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path, help="BBCP x64 installation directory")
    parser.add_argument("--platform", choices=PLATFORMS,
                        default="windows-x64" if os.name == "nt" else "linux-amd64")
    parser.add_argument("--source-only", action="store_true", help="omit all compiled Code/Sym files")
    parser.add_argument("--tests", action="store_true", help="also install optional test source modules")
    args = parser.parse_args()
    try:
        install(args.destination, args.platform, args.source_only, args.tests)
    except (ValueError, OSError) as exc:
        parser.exit(1, f"Install failed: {exc}\n")

if __name__ == "__main__":
    main()
