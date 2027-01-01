"""Exercise comparison and update paths using temporary data only."""
from contextlib import redirect_stdout
import io
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
import golden as g

LINE = b"demo.case  " + b"1" * 32 + b"  # fixture\n"
CHANGED = b"demo.case  " + b"2" * 32 + b"  # fixture\n"
EXTRA = b"demo.extra  " + b"3" * 32 + b"  # extra\n"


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

    def run_extended(self, reference_bytes, stdout, *, returncode=0,
                     executable=b"0", header=0):
        reference = self.root / "extended-v0.txt"
        if reference_bytes is not None:
            reference.write_bytes(reference_bytes)
        completed = subprocess.CompletedProcess(
            ["terra_golden", "--nightly"], returncode, stdout=stdout)
        output = io.StringIO()
        with patch.object(g, "version", return_value=header), \
                patch.object(g, "executable_version", return_value=executable), \
                patch.object(g.subprocess, "run", return_value=completed) as run, \
                redirect_stdout(output):
            code = g.check_extended("terra_golden", reference)
        return code, output.getvalue(), run

    def test_check_extended_matches(self):
        code, output, run = self.run_extended(LINE, LINE)
        self.assertEqual(code, 0)
        self.assertIn("Extended golden references match", output)
        self.assertEqual(run.call_args.args[0][1:], ["--nightly"])

    def test_check_extended_differences(self):
        code, output, _ = self.run_extended(LINE, CHANGED)
        self.assertEqual(code, 1)
        self.assertIn("Extended golden reference mismatch", output)
        self.assertIn("mismatch demo.case", output)
        self.assertIn("1" * 32, output)
        self.assertIn("2" * 32, output)

        code, output, _ = self.run_extended(LINE + EXTRA, LINE)
        self.assertEqual(code, 1)
        self.assertIn("missing demo.extra", output)
        self.assertIn("3" * 32, output)

        code, output, _ = self.run_extended(LINE, LINE + EXTRA)
        self.assertEqual(code, 1)
        self.assertIn("unexpected demo.extra", output)
        self.assertIn("3" * 32, output)

        code, output, _ = self.run_extended(LINE, LINE.rstrip())
        self.assertEqual(code, 1)
        self.assertIn("Extended output invalid", output)

    def test_check_extended_failures_and_skip(self):
        code, output, _ = self.run_extended(LINE, b"", returncode=1)
        self.assertEqual(code, 1)
        self.assertIn("Extended reference generation failed", output)

        code, output, _ = self.run_extended(LINE, b"", returncode=77)
        self.assertEqual(code, 77)
        self.assertIn("insufficient workers", output)

        with self.assertRaisesRegex(ValueError, "Cannot locate extended"):
            g.check_extended("terra_golden", self.root / "missing.txt")

        with self.assertRaisesRegex(ValueError, "Stale binary"):
            self.run_extended(LINE, LINE, executable=b"1", header=0)

    def test_extended_reference_discovery(self):
        with patch.object(g, "ROOT", self.root):
            with self.assertRaisesRegex(ValueError, "extended golden reference"):
                g.extended_reference(0)
            folder = self.root / "tests/data/golden"
            folder.mkdir(parents=True)
            path = folder / "extended-v0.txt"
            path.write_bytes(LINE)
            self.assertEqual(g.extended_reference(0), path)

    def test_main_check_extended_dispatch(self):
        with patch.object(g.sys, "argv", [
                "golden.py", "check-extended", "--exe", "terra_golden"]), \
                patch.object(g, "version", return_value=0), \
                patch.object(g, "extended_reference", return_value=self.root), \
                patch.object(g, "check_extended", return_value=77) as check:
            self.assertEqual(g.main(), 77)
        self.assertTrue(check.called)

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
