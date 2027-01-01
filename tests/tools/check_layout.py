#!/usr/bin/env python3
"""Validate the standalone Terra Core layout and scanner coverage."""
import argparse
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

EXPECTED_HEADERS = {
    "assert.h", "bits.h", "bytes.h", "error.h", "fp_env.h",
    "generator_version.h", "hash.h", "log.h", "memory.h", "parallel.h",
    "platform.h", "profile.h", "rng.h", "time.h", "version.h",
    "math/aabb.h", "math/dd.h", "math/detmath.h", "math/mat.h",
    "math/quat.h", "math/vec.h",
}
EXPECTED_DETMATH_CPP = {
    "acos.cpp", "asin.cpp", "atan.cpp", "atan2.cpp", "cbrt.cpp", "cos.cpp",
    "exp.cpp", "exp2.cpp", "hypot.cpp", "kernel_cos.cpp",
    "kernel_rem_pio2.cpp", "kernel_rem_pio2_large.cpp", "kernel_sin.cpp",
    "kernel_tan.cpp", "log.cpp", "log2.cpp", "pow.cpp", "sin.cpp", "tan.cpp",
}
EXPECTED_DETMATH_HEADERS = {"exp_data.h", "log2_data.h", "log_data.h", "pow_data.h", "port.h"}
EXPECTED_CMAKE = {
    "TerraCoreConfig.cmake.in", "TerraFpFlags.cmake", "TerraModule.cmake",
    "TerraVerifyRevision.cmake", "TerraRecordBuild.cmake", "TerraVersion.cmake", "TerraWarnings.cmake",
    "version.h.in",
}
EXPECTED_FIXTURES = {
    "atomic.txt", "flags.cmake", "hash.txt", "iteration.txt", "math.txt",
    "parallel.txt", "random.txt", "sort.txt", "throw.txt", "time.txt", "type.txt",
}
EXPECTED_GOLDEN = {"algebra.txt", "hash.txt", "math.txt", "parallel.txt", "rng.txt"}
GOLDEN_LINE = re.compile(rb"([a-z][a-z0-9_]*\.[a-z0-9_.]+)  [0-9a-f]{32}  # [ -~]+\n")
REQUIRED_FILES = [
    "CMakeLists.txt", "CMakePresets.json", "vcpkg.json", "vcpkg-configuration.json",
    "LICENSE", "NOTICE", "THIRD_PARTY_NOTICES.md",
    "third_party/xxhash/xxhash.h", "third_party/xxhash/LICENSE",
    "third_party/musl/COPYRIGHT", "src/CMakeLists.txt",
    "tests/CMakeLists.txt", "tests/support/golden_main.cpp",
    "tests/support/worker_capacity.h",
    "tests/data/math.bin", "tests/data/golden/extended-v0.txt",
    "tests/package/CMakeLists.txt", "tests/package/numeric.cpp",
    "tests/package/executor.cpp", "tests/package/check.py",
    "tests/package/revision.py",
    "tests/tools/check_determinism.py", "tests/tools/check_layout.py",
    "tests/tools/golden.py", "tests/tools/test_golden.py",
    "tests/tools/format.sh", "tests/tools/run_canary.sh",
    "tests/tools/run_canary.ps1", "tests/tools/run_fuzz.sh",
    "tests/tools/mathgen/import_math.py", "tests/tools/mathgen/ulp_check.py",
    "tests/tools/canary/main.cpp",
    "tests/bench/algebra_bench.cpp", "tests/bench/hash_bench.cpp",
    "tests/bench/parallel_bench.cpp", "tests/bench/ports/benchmark/portfile.cmake",
    "tests/bench/ports/benchmark/vcpkg.json", "tests/fuzz/bytes.cpp",
]
OBSOLETE_FILES = [
    "cmake/TerraFpFlags.cmake", "cmake/TerraModule.cmake", "cmake/TerraTesting.cmake",
    "cmake/TerraVersion.cmake", "cmake/TerraWarnings.cmake", "cmake/version.h.in",
    "golden/nightly-v0.txt", "golden/generator-v0/algebra.txt",
    "golden/generator-v0/hash.txt", "golden/generator-v0/math.txt",
    "golden/generator-v0/parallel.txt", "golden/generator-v0/rng.txt",
    "bench/algebra_bench.cpp", "bench/hash_bench.cpp", "bench/parallel_bench.cpp",
    "fuzz/bytes.cpp", "tests/golden_main.cpp", "tests/canary/main.cpp",
    "tools/check_determinism.py", "tools/format.sh", "tools/golden.py",
    "tools/run_canary.ps1", "tools/run_canary.sh", "tools/run_fuzz.sh",
    "tools/test_golden.py", "tools/mathgen/import_math.py", "tools/mathgen/ulp_check.py",
]
OBSOLETE_DIRS = ["src/core", "ports/benchmark", "tests/lint_fixtures"]


def fail(message):
    raise SystemExit(f"FAIL: {message}")


def run(cmd, expect_success=True):
    result = subprocess.run(cmd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if expect_success and result.returncode != 0:
        print(result.stdout)
        fail(f"command failed ({result.returncode}): {' '.join(map(str, cmd))}")
    return result


def check_files(source):
    for rel in REQUIRED_FILES:
        if not (source / rel).is_file():
            fail(f"missing required file: {rel}")

    hroot = source / "include/terra/core"
    headers = {p.relative_to(hroot).as_posix() for p in hroot.rglob("*.h")}
    if headers != EXPECTED_HEADERS:
        fail(f"public header set differs: missing={sorted(EXPECTED_HEADERS - headers)} "
             f"extra={sorted(headers - EXPECTED_HEADERS)}")

    top = {p.name for p in (source / "src").glob("*.cpp")}
    expected_top = {"fp_env.cpp", "hash.cpp", "log.cpp", "memory.cpp", "parallel.cpp", "version.cpp"}
    if top != expected_top:
        fail(f"top-level implementation set differs: {sorted(top ^ expected_top)}")

    dm = source / "src/detmath"
    cpp = {p.name for p in dm.glob("*.cpp")}
    dheaders = {p.name for p in dm.glob("*.h")}
    if cpp != EXPECTED_DETMATH_CPP:
        fail(f"detmath source set differs: {sorted(cpp ^ EXPECTED_DETMATH_CPP)}")
    if dheaders != EXPECTED_DETMATH_HEADERS:
        fail(f"detmath private header set differs: {sorted(dheaders ^ EXPECTED_DETMATH_HEADERS)}")

    cmake = {p.name for p in (source / "src/cmake").iterdir() if p.is_file()}
    if cmake != EXPECTED_CMAKE:
        fail(f"src/cmake helper set differs: {sorted(cmake ^ EXPECTED_CMAKE)}")

    fixtures = {p.name for p in (source / "tests/tools/lint_fixtures").iterdir() if p.is_file()}
    if fixtures != EXPECTED_FIXTURES:
        fail(f"lint fixture set differs: {sorted(fixtures ^ EXPECTED_FIXTURES)}")

    generator = {p.name for p in (source / "tests/data/golden/generator-v0").iterdir() if p.is_file()}
    if generator != EXPECTED_GOLDEN:
        fail(f"generator-v0 fixture set differs: {sorted(generator ^ EXPECTED_GOLDEN)}")

    config = json.loads((source / "vcpkg-configuration.json").read_text(encoding="utf8"))
    if config.get("overlay-ports") != ["./tests/bench/ports"]:
        fail("vcpkg-configuration.json overlay-ports is not ./tests/bench/ports")
    manifest = json.loads((source / "vcpkg.json").read_text(encoding="utf8"))
    if manifest.get("name") != "terra-core":
        fail("vcpkg.json manifest name is not terra-core")

    for rel in OBSOLETE_FILES:
        if (source / rel).exists():
            fail(f"obsolete layout path still exists: {rel}")
    for rel in OBSOLETE_DIRS:
        directory = source / rel
        if directory.exists() and any(p.is_file() for p in directory.rglob("*")):
            fail(f"files remain under obsolete directory: {rel}")


def read_golden(path):
    entries = {}
    for n, line in enumerate(path.read_bytes().splitlines(keepends=True), 1):
        match = GOLDEN_LINE.fullmatch(line)
        if not match:
            fail(f"{path.name} line {n}: invalid golden format or line ending")
        key = match.group(1).decode("ascii")
        if key in entries:
            fail(f"{path.name}: duplicate golden key {key}")
        if key.startswith("config."):
            fail(f"{path.name}: config key is not part of Core fixtures: {key}")
        entries[key] = line
    if not entries:
        fail(f"{path.name}: empty golden reference")
    return entries


def check_golden(source):
    regular = {}
    folder = source / "tests/data/golden/generator-v0"
    for name in sorted(EXPECTED_GOLDEN):
        entries = read_golden(folder / name)
        for key in entries:
            if key.split(".")[0] != name[:-4]:
                fail(f"{name}: misplaced golden key {key}")
        if regular.keys() & entries.keys():
            fail(f"{name}: duplicate key across generator-v0 files")
        regular.update(entries)
    if len(regular) != 26:
        fail(f"regular golden selection has {len(regular)} records, expected 26")

    extended = read_golden(source / "tests/data/golden/extended-v0.txt")
    if len(extended) != 26:
        fail(f"extended golden selection has {len(extended)} records, expected 26")
    if set(extended) != set(regular):
        fail("extended golden key set differs from regular golden key set")
    return regular, extended


def check_scanner(source, work):
    scanner = source / "tests/tools/check_determinism.py"
    real = run([sys.executable, "-B", str(scanner), "--source", str(source)])
    match = re.search(r"Scanned (\d+) production headers, (\d+) production sources", real.stdout)
    if not match:
        print(real.stdout)
        fail("scanner summary is missing")
    header_count, source_count = int(match.group(1)), int(match.group(2))
    if header_count <= 0 or source_count <= 0:
        fail("scanner reported zero production headers or sources")

    fixtures = run([sys.executable, "-B", str(scanner), "--test"])
    if "11 negative fixtures passed" not in fixtures.stdout:
        print(fixtures.stdout)
        fail("negative fixture suite did not pass all 11 fixtures")

    copy = work / "scanner-source"
    copy.mkdir(parents=True)
    shutil.copy2(source / "CMakeLists.txt", copy / "CMakeLists.txt")
    shutil.copytree(source / "include", copy / "include")

    def ignore_src(dirpath, names):
        if Path(dirpath).resolve() == (source / "src").resolve():
            return {n for n in names if n in ("api", "config")}
        return set()

    shutil.copytree(source / "src", copy / "src", ignore=ignore_src)
    (copy / "tests").mkdir()
    shutil.copy2(source / "tests/CMakeLists.txt", copy / "tests/CMakeLists.txt")
    with (copy / "src/hash.cpp").open("a", encoding="utf8") as handle:
        handle.write("\nvoid terra_injected_probe(double x) { (void)std::sin(x); }\n")

    bad = run([sys.executable, "-B", str(scanner), "--source", str(copy)], expect_success=False)
    if bad.returncode == 0:
        fail("scanner missed the injected production violation")
    if not re.search(r"^src/hash\.cpp:\d+: math$", bad.stdout, re.MULTILINE):
        print(bad.stdout)
        fail("scanner did not report the injected src/hash.cpp math violation")

    empty = work / "empty-source"
    (empty / "include/terra/core").mkdir(parents=True)
    (empty / "src/cmake").mkdir(parents=True)
    (empty / "tests").mkdir()
    for rel in ("CMakeLists.txt", "src/CMakeLists.txt",
                "src/cmake/TerraModule.cmake", "tests/CMakeLists.txt"):
        (empty / rel).write_text("# empty\n", encoding="utf8")
    empty_result = run([sys.executable, "-B", str(scanner), "--source", str(empty)],
                       expect_success=False)
    if empty_result.returncode == 0 or "No production headers or sources" not in empty_result.stdout:
        print(empty_result.stdout)
        fail("scanner accepted an empty production tree")
    return header_count, source_count


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", required=True, type=Path)
    parser.add_argument("--work", required=True, type=Path)
    args = parser.parse_args()
    source = args.source.resolve()
    work = args.work.resolve()
    if not source.is_dir():
        fail(f"source does not exist: {source}")
    if work == source or source in work.parents or work in source.parents:
        fail("--work and --source must be disjoint")
    if work.exists():
        if not work.is_dir() or any(work.iterdir()):
            fail("--work must be a new or empty directory")
    else:
        work.mkdir(parents=True)

    check_files(source)
    regular, extended = check_golden(source)
    header_count, source_count = check_scanner(source, work)
    print(f"PASS layout: {len(EXPECTED_HEADERS)} public headers, "
          f"{len(EXPECTED_DETMATH_CPP) + 6} implementation sources, {len(EXPECTED_CMAKE)} build helpers")
    print(f"PASS golden fixtures: {len(regular)} regular and {len(extended)} extended records; no config keys")
    print(f"PASS scanner: {header_count} production headers, {source_count} production sources; 11 negative fixtures")
    print("PASS scanner: injected src/hash.cpp violation detected; empty scan rejected")


if __name__ == "__main__":
    main()
