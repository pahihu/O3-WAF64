#!/usr/bin/env python3
"""Compile installed ODC sources with the native BBCP ARM64 command compiler."""
import argparse
from pathlib import Path
import re
import subprocess
from odc_source import read
ROOT = Path(__file__).resolve().parent
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('workspace', type=Path)
    parser.add_argument('command', type=Path)
    parser.add_argument('--tests', action='store_true')
    args=parser.parse_args()
    work=args.workspace.resolve()
    command=args.command.resolve()
    order=(ROOT/'macos-compile-order.txt').read_text().splitlines()
    if args.tests:
        order += ['O3bb/Mod/'+n+'.odc' for n in ('HostCheck','DbTest','HttpCheck')]
    files=[]
    try:
        # Keep the ODC files authoritative. Export as ordinary CP only for the
        # headless compiler; never overwrite existing workspace source files.
        for item in order:
            source=read(work/item).replace('\ufffc',' ')
            name=re.search(r'\bMODULE\s+(\w+)',re.sub(r'\(\*.*?\*\)',' ',source,flags=re.S)).group(1)
            path=work/(name+'.cp')
            with path.open('x',encoding='utf-8') as out:
                files.append(path)
                out.write(source+'\n')
        subprocess.run([str(command),'compile-compat',*(p.name for p in files)],cwd=work,check=True)
    finally:
        for path in files: path.unlink()
if __name__=='__main__': main()
