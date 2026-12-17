#!/usr/bin/env python3
"""Validate the generated source and object layout for all platforms."""
import importlib.util
from pathlib import Path
import tempfile
import unittest

root = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('install',root/'install.py')
install = importlib.util.module_from_spec(spec); spec.loader.exec_module(install)

class InstallTests(unittest.TestCase):
    def check_platform(self, target, source_only):
        with tempfile.TemporaryDirectory() as name:
            path = Path(name)
            mac = target == 'macos-arm64'
            if mac:
                for file in ('Dev/Sym/CPVarm64.osf','System/Code/Kernel.ocf'):
                    (path/file).parent.mkdir(parents=True,exist_ok=True)
                    (path/file).touch()
            else:
                (path/('BlackBoxInterp.exe' if target=='windows-x64' else 'blackboxInterpLinux')).touch()
            install.install(path,target,source_only,True)
            selected = 'Winsock' if target=='windows-x64' else 'Posix'
            rejected = 'Posix' if target=='windows-x64' else 'Winsock'
            self.assertTrue((path/'O3bb/Mod'/f'{selected}.odc').is_file())
            self.assertFalse((path/'O3bb/Mod'/f'{rejected}.odc').exists())
            self.assertTrue((path/'O3bb/Mod/HostCheck.odc').is_file())
            self.assertTrue((path/'O3bb/CompileList.odc').is_file())
            count = 0
            for sub in install.SUBS:
                code = {p.stem for p in (path/sub/'Code').glob('*.ocf')}
                sym = {p.stem for p in (path/sub/'Sym').glob('*.osf')}
                mods = {p.stem for p in (path/sub/'Mod').glob('*.odc')}
                if sub == 'O3bb': mods -= {'HostCheck','DbTest','HttpCheck'}
                interfaces = {'Posix','Odbc'} if mac and sub == 'O3bb' and not source_only else set()
                self.assertEqual(code|interfaces,sym)
                self.assertEqual(sym,set() if source_only else mods)
                count += len(mods)
            self.assertEqual(count,75)
            sample=path/'App/Objects/AppMovies.Movie.txt'
            before=sample.read_bytes()
            with self.assertRaises(ValueError): install.install(path,target)
            self.assertEqual(sample.read_bytes(),before)
    def test_mac_binary(self): self.check_platform('macos-arm64',False)
    def test_mac_source(self): self.check_platform('macos-arm64',True)
    def test_linux_binary(self): self.check_platform('linux-amd64',False)
    def test_windows_binary(self): self.check_platform('windows-x64',False)
    def test_linux_source(self): self.check_platform('linux-amd64',True)
    def test_windows_source(self): self.check_platform('windows-x64',True)

if __name__ == '__main__': unittest.main()
