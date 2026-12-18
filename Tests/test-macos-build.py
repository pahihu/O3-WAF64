#!/usr/bin/env python3
"""Check macOS build/HTTP launcher arguments without a native BBCP runtime."""
import importlib.util
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import install

spec = importlib.util.spec_from_file_location('build_macos', ROOT / 'build-macos.py')
build = importlib.util.module_from_spec(spec)
spec.loader.exec_module(build)


class MacBuildTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name) / "workspace"
        self.command = Path(temp.name) / "BlackBox.app/Contents/MacOS/bbcp-command.macho"
        for file in ('Dev/Sym/CPVarm64.osf', 'System/Code/Kernel.ocf'):
            path = self.work / file
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()
        install.install(self.work, 'macos-arm64', source_only=True, tests=True)

    def build(self, tests=False, fail=False):
        order = (ROOT / 'macos-compile-order.txt').read_text().splitlines()
        if tests:
            order += ['O3bb/Mod/' + n + '.odc' for n in ('HostCheck', 'DbTest', 'HttpCheck')]
        # The installed sources must not be modified, and ALL files must
        # exist by the time the native compiler runs.
        before = {name: (self.work / name).read_bytes() for name in order}
        expected = [n.split('/')[0] + Path(n).stem + '.cp' for n in order]

        def compile_(args, *, cwd, check):
            self.assertEqual(args, [str(self.command), 'compile', *expected])
            self.assertEqual(cwd, self.work)
            self.assertTrue(check)
            for name in expected:
                self.assertIn('MODULE ' + Path(name).stem, (cwd / name).read_text())
            if fail:
                raise subprocess.CalledProcessError(1, args)

        argv = ['build-macos.py', str(self.work), str(self.command)]
        if tests:
            argv.append('--tests')
        with patch.object(sys, 'argv', argv), patch('subprocess.run', side_effect=compile_) as run:
            if fail:
                with self.assertRaises(subprocess.CalledProcessError):
                    build.main()
            else:
                build.main()
            run.assert_called_once()
        self.assertEqual(list(self.work.glob('*.cp')), [])
        for name, content in before.items():
            self.assertEqual((self.work / name).read_bytes(), content)

    def test_build(self):
        self.build()

    def test_build_with_tests(self):
        self.build(tests=True)

    def test_compiler_failure_no_retry(self):
        self.build(fail=True)

    def test_existing_source_preserved(self):
        existing = self.work / 'O3baseSort.cp'
        existing.write_text('existing source')
        with patch.object(sys, 'argv', ['build-macos.py', str(self.work), str(self.command)]), \
                patch('subprocess.run') as run:
            with self.assertRaises(FileExistsError):
                build.main()
            run.assert_not_called()
        self.assertEqual(existing.read_text(), 'existing source')
        self.assertEqual(list(self.work.glob('*.cp')), [existing])

    def test_http_witness_compile(self):
        # Stop just before launching the server; verify the witness is
        # compiled with the same supported command, in a disposable copy.
        class CompileWitnessDone(Exception):
            pass

        def compile_(args, *, cwd, env, check):
            self.assertEqual(args, [str(self.command), 'compile', 'O3bbHttpCheck.cp'])
            self.assertNotEqual(cwd, self.work)
            self.assertEqual((cwd / 'O3bbHttpCheck.cp').read_bytes(),
                             (ROOT / 'Tests/Mac/O3bbHttpCheck.cp').read_bytes())
            self.assertTrue(check)
            raise CompileWitnessDone

        argv = ['http-check.py', str(self.work), str(self.command)]
        with patch.object(sys, 'argv', argv), patch.object(sys, 'platform', 'darwin'), \
                patch('socket.socket'), patch('subprocess.run', side_effect=compile_) as run:
            with self.assertRaises(CompileWitnessDone):
                runpy.run_path(str(ROOT / 'Tests/http-check.py'), run_name='__main__')
            run.assert_called_once()


if __name__ == '__main__':
    unittest.main()
