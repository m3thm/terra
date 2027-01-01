"""F4 golden files. Use binary I/O to preserve LF on Windows."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys


def find_root(start):
    directory = Path(start).resolve()
    if directory.is_file():
        directory = directory.parent
    for candidate in (directory, *directory.parents):
        if ((candidate / "CMakePresets.json").is_file()
                and (candidate / "CMakeLists.txt").is_file()
                and (candidate / "include/terra/core").is_dir()
                and (candidate / "tests/CMakeLists.txt").is_file()):
            return candidate
    raise ValueError(f"Cannot locate Terra source root from {start}")


def find_header(root):
    path = root / "include/terra/core/generator_version.h"
    if path.is_file():
        return path
    raise ValueError(f"Cannot locate generator_version.h under {root}")


ROOT = find_root(__file__)
HEADER = find_header(ROOT)
LINE = re.compile(rb"([a-z][a-z0-9_]*\.[a-z0-9_.]+)  [0-9a-f]{32}  # [ -~]+\n")


def version():
    m = re.search(r"\bkGeneratorVersion\s*=\s*(\d+)[uU]?\s*;",
                  HEADER.read_text(encoding="utf8"))
    if not m:
        raise ValueError("Cannot read kGeneratorVersion")
    return int(m[1])


def reference_folder(v):
    folder = ROOT / f"tests/data/golden/generator-v{v}"
    if folder.is_dir():
        return folder
    raise ValueError(f"Cannot locate golden reference folder for v{v}")


def extended_reference(v):
    path = ROOT / f"tests/data/golden/extended-v{v}.txt"
    if path.is_file():
        return path
    raise ValueError(f"Cannot locate extended golden reference for v{v}")


def parse(data, label):
    result = {}
    for n, line in enumerate(data.splitlines(keepends=True), 1):
        m = LINE.fullmatch(line)
        if not m:
            raise ValueError(f"{label} line {n}: invalid format or line ending")
        key = m[1].decode("ascii")
        if key in result:
            raise ValueError(f"{label}: duplicate {key}")
        result[key] = line
    if not result or list(result) != sorted(result):
        raise ValueError(f"{label}: empty or out of order")
    return result


def read_refs(folder):
    result = {}
    for path in sorted(folder.glob("*.txt")):
        if path.name == "config.txt":
            # Legacy Config fixture remains in the old tree until C5.
            continue
        for name, line in parse(path.read_bytes(), path.name).items():
            if name.split(".")[0] != path.stem or name in result:
                raise ValueError(f"{path}: misplaced or duplicate {name}")
            result[name] = line
    if not result:
        raise ValueError(f"{folder}: no committed golden entries")
    return result


def difference(a, b, left, right):
    for key in sorted(a.keys() | b.keys()):
        if a.get(key) != b.get(key):
            return (f"{left} vs {right}: first difference at {key}\n"
                    f"{left}: {a.get(key, b'missing')!r}\n"
                    f"{right}: {b.get(key, b'missing')!r}")
    return ""


def compare(paths, refs):
    if not refs:
        raise ValueError("No committed golden entries")
    paths = [Path(path) for path in paths]
    if not paths:
        raise ValueError("No local output files supplied")
    names = set()
    for path in paths:
        if path.name in names:
            raise ValueError(f"Duplicate local output name: {path.name}")
        names.add(path.name)
    issues = []
    for path in paths:
        if not path.is_file():
            issues.append(f"Missing local output file: {path}")
            continue
        try:
            output = parse(path.read_bytes(), str(path))
        except ValueError as exc:
            issues.append(str(exc))
            continue
        issue = difference(refs, output, "committed", path.name)
        if issue:
            issues.append(issue)
    if issues:
        raise ValueError("\n".join(issues))
    print(f"PASS: {len(paths)} local output(s) match the committed baseline "
          f"(byte for byte, entries = {len(refs)}).")


def executable_version(exe):
    return subprocess.check_output(
        [str(Path(exe).resolve()), "--generator-version"]).strip()


def check_executable_version(exe, v):
    got = executable_version(exe)
    if got != str(v).encode():
        reported = got.decode("ascii", "replace")
        raise ValueError(
            f"Stale binary: executable reports {reported}, expected generator "
            f"v{v}; rebuild terra_golden")


def run(exe, mode, v):
    exe = Path(exe).resolve()
    check_executable_version(exe, v)
    raw = subprocess.check_output(
        [str(exe)], env={**os.environ, "TERRA_GOLDEN_MODE": mode})
    return parse(raw, str(exe))


def record_digest(line):
    parts = line.split(b"  ", 2)
    return parts[1].decode("ascii") if len(parts) >= 2 else "invalid"


def check_extended(executable, reference):
    reference = Path(reference)
    if not reference.is_file():
        raise ValueError(f"Cannot locate extended golden reference: {reference}")
    exe = Path(executable).resolve()
    v = version()
    check_executable_version(exe, v)
    result = subprocess.run(
        [str(exe), "--nightly"], stdout=subprocess.PIPE, check=False)
    if result.returncode == 77:
        print("Extended verification unavailable: insufficient workers")
        return 77
    if result.returncode != 0:
        print(f"Extended reference generation failed (exit {result.returncode})")
        return 1
    expected_bytes = reference.read_bytes()
    actual_bytes = result.stdout
    if actual_bytes == expected_bytes:
        print("Extended golden references match")
        return 0
    print("Extended golden reference mismatch")
    expected = parse(expected_bytes, str(reference))
    try:
        actual = parse(actual_bytes, str(exe))
    except ValueError as exc:
        print(f"Extended output invalid: {exc}")
        return 1
    for key in sorted(expected.keys() | actual.keys()):
        if expected.get(key) == actual.get(key):
            continue
        if key not in actual:
            print(f"missing {key}: expected {record_digest(expected[key])}")
        elif key not in expected:
            print(f"unexpected {key}: actual {record_digest(actual[key])}")
        else:
            print(f"mismatch {key}: expected {record_digest(expected[key])} "
                  f"actual {record_digest(actual[key])}")
    return 1


def update(folder, old, new, reason, v):
    if not reason.strip() or len(reason.splitlines()) != 1:
        raise ValueError("Supply a single-line reason")
    missing = old.keys() - new.keys()
    if missing:
        raise ValueError(f"Refusing to drop entries: {sorted(missing)}")
    if old == new:
        print("No golden changes. Changelog unchanged.")
        return
    if v and any(old[k] != new[k] for k in old):
        raise ValueError("Released baseline differs. Review and bump the generator version first.")
    groups = {}
    for key, line in new.items():
        groups.setdefault(key.split(".")[0], bytearray()).extend(line)
    log = ROOT / "docs/generator-changelog.md"
    history = log.read_text(encoding="utf8").rstrip()
    folder.mkdir(parents=True, exist_ok=True)
    for area, data in groups.items():
        (folder / (area + ".txt")).write_bytes(data)
    decision = "retain pre-release v0" if not v else f"record generator v{v}"
    log.write_bytes((history + f"\n\n### Golden update · {decision}\n\n{reason.strip()}\n").encode())
    print(f"Updated {folder}. Review the golden files and changelog together.")


def main():
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest="cmd", required=True)
    for cmd in ("check", "update", "check-extended"):
        sub = commands.add_parser(cmd)
        default = (Path("build/dev/tests/terra_golden.exe") if os.name == "nt"
                   else Path("build/dev/tests/terra_golden"))
        sub.add_argument("--exe", type=Path, default=ROOT / default)
        if cmd == "update":
            sub.add_argument("--reason", required=True)
    compare_parser = commands.add_parser("compare")
    compare_parser.add_argument("files", nargs="+", type=Path)
    args = parser.parse_args()
    v = version()
    if args.cmd == "compare":
        compare(args.files, read_refs(reference_folder(v)))
        return 0
    if args.cmd == "check-extended":
        return check_extended(args.exe, extended_reference(v))
    folder = reference_folder(v)
    refs = read_refs(folder)
    actual = run(args.exe, "print" if args.cmd == "check" else "update", v)
    if args.cmd == "update":
        update(folder, refs, actual, args.reason, v)
    else:
        issue = difference(refs, actual, "committed", str(args.exe))
        if issue:
            raise ValueError(issue)
        print(f"PASS: generator v{v}, matched entries = {len(actual)}.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        sys.exit(f"FAIL: {exc}")
