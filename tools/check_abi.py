"""Check exports, or install a Ninja build and exercise its CMake package."""
import argparse
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def symbols(binary):
    if sys.platform == "win32":
        output = subprocess.check_output(["dumpbin", "/nologo", "/exports", binary])
        rows = re.findall(rb"(?m)^\s*\d+\s+[0-9a-fA-F]+\s+[0-9a-fA-F]+\s+(\S+)", output)
        return [s.decode("ascii") for s in rows]
    if sys.platform == "darwin":
        raw = subprocess.check_output(["nm", "-gUj", binary], text=True)
        return [s.removeprefix("_") for s in raw.splitlines() if s]
    raw = subprocess.check_output(["nm", "-D", "--defined-only", "--format=posix", binary],
                                  text=True)
    return [row.split()[0] for row in raw.splitlines() if row.strip()]


def check(binary):
    expected = (ROOT / "docs/abi/terra_symbols.txt").read_text(encoding="ascii").splitlines()
    actual = sorted(symbols(binary))
    if not expected or expected != sorted(set(expected)) or actual != expected:
        sys.exit(f"ABI mismatch in {binary}\nexpected {expected}\nactual {actual}")
    print(f"PASS {binary} exports exactly {len(actual)} symbols", flush=True)


def run(*args):
    subprocess.run(args, check=True)


def package(build, static_only):
    cache = (build / "CMakeCache.txt").read_text(encoding="utf8")
    config = re.search(r"(?m)^CMAKE_BUILD_TYPE:\w+=(\w+)$", cache)
    if not config:
        sys.exit("Expected a single-configuration Ninja build")
    with tempfile.TemporaryDirectory(dir=build) as folder:
        prefix = Path(folder).resolve() / "stage"
        consumer = prefix.parent / "client"
        run("cmake", "--install", build, "--prefix", prefix)
        headers = sorted(p.name for p in (prefix / "include").rglob("*") if p.is_file())
        if headers != ["terra.h", "terra_export.h"]:
            sys.exit(f"Unexpected installed headers {headers}")
        name = {"win32": "terra.dll", "darwin": "libterra.dylib"}.get(sys.platform, "libterra.so")
        libs = list(prefix.rglob(name))
        if len(libs) != int(not static_only):
            sys.exit(f"Unexpected shared libraries {libs}")
        if libs:
            check(libs[0])
        run("cmake", "-S", ROOT / "tests/api/consumer", "-B", consumer, "-G", "Ninja",
            "-Dprefix=" + prefix.as_posix(), "-DCMAKE_BUILD_TYPE=" + config[1],
            "-DSTATIC_ONLY=" + ("ON" if static_only else "OFF"))
        run("cmake", "--build", consumer)
        run("ctest", "--test-dir", consumer, "--output-on-failure", "--no-tests=error")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("path", type=Path)
    parser.add_argument("--package", action="store_true")
    parser.add_argument("--static-only", action="store_true")
    opts = parser.parse_args()
    if opts.package:
        package(opts.path.resolve(), opts.static_only)
    else:
        check(opts.path.resolve())
