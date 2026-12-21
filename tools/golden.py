"""F4 golden files. Use binary I/O to preserve LF on Windows."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "src/core/include/terra/core/generator_version.h"
LINE = re.compile(rb"([a-z][a-z0-9_]*\.[a-z0-9_.]+)  [0-9a-f]{32}  # [ -~]+\n")
MATRIX = {f"golden-{os_name}-{cfg}"
          for os_name in ("ubuntu-24.04", "ubuntu-24.04-arm", "windows-2025", "macos-15")
          for cfg in ("debug", "release")}

def version():
    m = re.search(r"\bkGeneratorVersion\s*=\s*(\d+)[uU]?\s*;", HEADER.read_text(encoding="utf8"))
    if not m:
        raise ValueError("Cannot read kGeneratorVersion")
    return int(m[1])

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
        for name, line in parse(path.read_bytes(), path.name).items():
            if name.split(".")[0] != path.stem or name in result:
                raise ValueError(f"{path}: misplaced or duplicate {name}")
            result[name] = line
    return result

def difference(a, b, left, right):
    for key in sorted(a.keys() | b.keys()):
        if a.get(key) != b.get(key):
            return (f"{left} vs {right}: first difference at {key}\n"
                    f"{left}: {a.get(key, b'missing')!r}\n"
                    f"{right}: {b.get(key, b'missing')!r}")
    return ""

def compare(folder, refs):
    if not refs:
        raise ValueError("No committed golden entries")
    found = {p.name for p in folder.glob("golden-*") if p.is_dir()}
    if found != MATRIX:
        raise ValueError(f"Missing {sorted(MATRIX-found)}, unexpected {sorted(found-MATRIX)}")
    base = sorted(found)[0]
    outputs = {}
    for label in sorted(found):
        raw = (folder / label / "golden.txt").read_bytes()
        outputs[label] = parse(raw, label)
    issues = []
    for label in sorted(found):
        issue = difference(outputs[base], outputs[label], base, label)
        if issue:
            issues.append(issue)
    issue = difference(refs, outputs[base], "committed", base)
    if issue:
        issues.append(issue)
    if issues:
        raise ValueError("\n".join(issues))
    print(f"PASS: {len(found)} builds match the committed baseline (byte for byte, entries = {len(refs)}).")

def run(exe, mode, v):
    exe = str(exe.resolve())
    got = subprocess.check_output([exe, "--generator-version"]).strip()
    if got != str(v).encode():
        raise ValueError("Stale binary: rebuild terra_golden")
    raw = subprocess.check_output([exe], env={**os.environ, "TERRA_GOLDEN_MODE": mode})
    return parse(raw, exe)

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
    for cmd in ("check", "update"):
        sub = commands.add_parser(cmd)
        default = ("windows-msvc-release/terra_golden.exe" if os.name == "nt"
                   else "macos-clang-release/terra_golden" if sys.platform == "darwin"
                   else "linux-gcc-release/terra_golden")
        sub.add_argument("--exe", type=Path, default=ROOT / "build" / default)
        if cmd == "update":
            sub.add_argument("--reason", required=True)
    commands.add_parser("compare").add_argument("directory", type=Path)
    args = parser.parse_args()
    v = version()
    folder = ROOT / "golden" / f"generator-v{v}"
    refs = read_refs(folder)
    if args.cmd == "compare":
        compare(args.directory, refs)
        return
    actual = run(args.exe, "print" if args.cmd == "check" else "update", v)
    if args.cmd == "update":
        update(folder, refs, actual, args.reason, v)
    else:
        issue = difference(refs, actual, "committed", str(args.exe))
        if issue:
            raise ValueError(issue)
        print(f"PASS: generator v{v}, matched entries = {len(actual)}.")

if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        sys.exit(f"FAIL: {exc}")
