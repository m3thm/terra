"""Exercise comparison and update paths using temporary data only."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import golden as g

LINE = b"demo.case  " + b"1" * 32 + b"  # fixture\n"
CHANGED = b"demo.case  " + b"2" * 32 + b"  # fixture\n"


class GoldenTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.refs = g.parse(LINE, "fixture")

    def test_invalid(self):
        for data in (b"", LINE + LINE, LINE.rstrip(),
                     LINE.replace(b"\n", b"\r\n"),
                     LINE.replace(b"1", b"X"),
                     LINE + LINE.replace(b"demo", b"abc")):
            with self.assertRaises(ValueError):
                g.parse(data, "bad")

    def test_compare_local_files(self):
        first = self.root / "first.txt"
        second = self.root / "second.txt"
        first.write_bytes(LINE)
        second.write_bytes(LINE)
        before = {first: first.read_bytes(), second: second.read_bytes()}

        g.compare([first], self.refs)
        g.compare([first, second], self.refs)
        self.assertEqual(first.read_bytes(), before[first])
        self.assertEqual(second.read_bytes(), before[second])

        bad = self.root / "bad.txt"
        bad.write_bytes(CHANGED)
        with self.assertRaisesRegex(ValueError, "first difference at demo.case"):
            g.compare([first, bad], self.refs)
        self.assertEqual(bad.read_bytes(), CHANGED)

        with self.assertRaisesRegex(ValueError, "No local output files"):
            g.compare([], self.refs)
        with self.assertRaisesRegex(ValueError, "Missing local output file"):
            g.compare([self.root / "missing.txt"], self.refs)

        one = self.root / "one"
        two = self.root / "two"
        one.mkdir()
        two.mkdir()
        a = one / "same.txt"
        b = two / "same.txt"
        a.write_bytes(LINE)
        b.write_bytes(LINE)
        with self.assertRaisesRegex(ValueError, "Duplicate local output name"):
            g.compare([a, b], self.refs)

        malformed = self.root / "malformed.txt"
        malformed.write_bytes(LINE.rstrip())
        with self.assertRaisesRegex(ValueError, "invalid format"):
            g.compare([malformed], self.refs)

    def test_discovery(self):
        root = self.root / "project"
        (root / "tests/tools").mkdir(parents=True)
        (root / "include/terra/core").mkdir(parents=True)
        (root / "tests/CMakeLists.txt").write_text("", encoding="utf8")
        (root / "CMakePresets.json").write_text("{}", encoding="utf8")
        (root / "CMakeLists.txt").write_text("", encoding="utf8")
        script = root / "tests/tools/golden.py"
        script.write_text("", encoding="utf8")
        self.assertEqual(g.find_root(script), root.resolve())

        old = root / "src/core/include/terra/core/generator_version.h"
        old.parent.mkdir(parents=True)
        old.write_text("", encoding="utf8")
        with self.assertRaises(ValueError):
            g.find_header(root)

        new = root / "include/terra/core/generator_version.h"
        new.parent.mkdir(parents=True, exist_ok=True)
        new.write_text("", encoding="utf8")
        self.assertEqual(g.find_header(root), new)

        old_ref = root / "golden/generator-v0"
        old_ref.mkdir(parents=True)
        with patch.object(g, "ROOT", root):
            with self.assertRaises(ValueError):
                g.reference_folder(0)
        new_ref = root / "tests/data/golden/generator-v0"
        new_ref.mkdir(parents=True)
        with patch.object(g, "ROOT", root):
            self.assertEqual(g.reference_folder(0), new_ref)

    def test_read_refs_ignores_legacy_config(self):
        folder = self.root / "golden"
        folder.mkdir()
        (folder / "demo.txt").write_bytes(LINE)
        (folder / "config.txt").write_bytes(
            b"config.canonical  " + b"0" * 32 + b"  # legacy config\n")
        self.assertEqual(g.read_refs(folder), self.refs)

    def test_check_does_not_rewrite(self):
        folder = self.root / "golden/generator-v0"
        folder.mkdir(parents=True)
        (folder / "demo.txt").write_bytes(LINE)
        before = (folder / "demo.txt").read_bytes()
        with patch.object(g, "ROOT", self.root), \
                patch.object(g, "reference_folder", return_value=folder), \
                patch.object(g, "version", return_value=0), \
                patch.object(g, "run", return_value=self.refs), \
                patch.object(g.sys, "argv", ["golden.py", "check"]):
            g.main()
        self.assertEqual((folder / "demo.txt").read_bytes(), before)

    def test_update(self):
        folder = self.root / "golden/generator-v0"
        log = self.root / "docs/generator-changelog.md"
        log.parent.mkdir()
        log.write_text("# History\n", encoding="utf8")
        with patch.object(g, "ROOT", self.root):
            with self.assertRaises(ValueError):
                g.update(folder, {}, self.refs, " ", 0)
            g.update(folder, {}, self.refs, "initial fixture", 0)
            self.assertEqual(g.read_refs(folder), self.refs)
            before = log.read_bytes()
            self.assertIn(b"initial fixture", before)
            g.update(folder, self.refs, self.refs, "unchanged", 0)
            self.assertEqual(before, log.read_bytes())
            with self.assertRaises(ValueError):
                g.update(folder, self.refs, {}, "missing", 0)
            with self.assertRaises(ValueError):
                g.update(folder, self.refs, g.parse(CHANGED, "other"), "edit", 1)


if __name__ == "__main__":
    unittest.main()
