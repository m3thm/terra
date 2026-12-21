"""Exercise comparison and update paths using temporary data only."""
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import golden as g

LINE = b"demo.case  " + b"1"*32 + b"  # fixture\n"

class GoldenTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.refs = g.parse(LINE, "fixture")

    def test_invalid(self):
        for data in (b"", LINE+LINE, LINE.rstrip(), LINE.replace(b"\n", b"\r\n"),
                     LINE.replace(b"1", b"X"), LINE+LINE.replace(b"demo", b"abc")):
            with self.assertRaises(ValueError):
                g.parse(data, "bad")

    def test_matrix(self):
        with self.assertRaisesRegex(ValueError, "Missing"):
            g.compare(self.root, self.refs)
        for name in sorted(g.MATRIX):
            path = self.root / name / "golden.txt"
            path.parent.mkdir()
            path.write_bytes(LINE)
        g.compare(self.root, self.refs)
        with self.assertRaisesRegex(ValueError, "committed"):
            g.compare(self.root, g.parse(LINE.replace(b"1", b"2"), "other"))
        path.write_bytes(LINE.replace(b"1", b"3"))
        with self.assertRaisesRegex(ValueError, "first difference at demo.case"):
            g.compare(self.root, self.refs)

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
                g.update(folder, self.refs, g.parse(LINE.replace(b"1", b"2"), "other"), "edit", 1)

if __name__ == "__main__":
    unittest.main()
