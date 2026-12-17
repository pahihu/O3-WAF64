"""Standard-library tests for source staging and transitive import ordering."""
import importlib.util
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
SPEC = importlib.util.spec_from_file_location("build_jvm", ROOT / "build-jvm.py")
build = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(build)


class SourceTests(unittest.TestCase):
    def test_nested_comments_and_aliases(self):
        src = '(* MODULE Wrong; (* IMPORT Wrong; *) *) MODULE M; IMPORT A := B, C; END M.'
        self.assertEqual(build.header(src), ("M", ["B", "C"]))

    def test_unicode(self):
        src = 'MODULE M; (* München *) CONST s = "©³"; END M.'
        actual = build.compiler_ascii(src)
        self.assertTrue(actual.isascii())
        self.assertIn(r'!"\u00A9\u00B3"', actual)
        self.assertEqual(actual.count("\n"), src.count("\n"))

    def test_dependencies(self):
        modules = {"A": (None, "", ["B", "C"]), "B": (None, "", ["C"]),
                   "C": (None, "", [])}
        self.assertEqual(build.order(modules, ["A"]), ["C", "B", "A"])
        with self.assertRaisesRegex(ValueError, "missing module"):
            build.order(modules, ["D"])
        modules["C"] = (None, "", ["A"])
        with self.assertRaisesRegex(ValueError, "cyclic import"):
            build.order(modules, ["A"])

    def test_checked_adaptation(self):
        modules = build.inventory()
        original = modules["O3baseStrings"][1]
        adapted = build.adapt("O3baseStrings", original)
        self.assertIn("ELSE RETURN 0", adapted)
        self.assertNotEqual(original, adapted)
        with self.assertRaises(ValueError):
            build.adapt("O3baseStrings", "unexpected change")

    def test_real_sources(self):
        modules = build.inventory()
        self.assertIn("O3baseConst", modules)
        self.assertIn("AppStartup", modules)
        self.assertEqual(build.order(modules, ["O3baseCrypt"]),
                         ["O3baseConst", "O3baseCrypt"])
        self.assertNotIn("O3bbViews", modules)
        for name, (_, source, _) in modules.items():
            self.assertEqual(build.header(source)[0], name)
            adapted = build.adapt(name, source)
            self.assertEqual(build.header(adapted)[0], name)
            self.assertTrue(build.compiler_ascii(adapted).isascii())


if __name__ == "__main__":
    unittest.main()
