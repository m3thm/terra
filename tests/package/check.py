#!/usr/bin/env python3
"""Relocation, identity and consumer checks for an installed TerraCore prefix."""
import argparse
import ctypes
import json
import platform
import re
import shutil
import subprocess
import sys
from pathlib import Path

EXPECTED_HEADERS = {
    "terra/core/assert.h",
    "terra/core/bits.h",
    "terra/core/bytes.h",
    "terra/core/error.h",
    "terra/core/fp_env.h",
    "terra/core/generator_version.h",
    "terra/core/hash.h",
    "terra/core/log.h",
    "terra/core/math/aabb.h",
    "terra/core/math/dd.h",
    "terra/core/math/detmath.h",
    "terra/core/math/mat.h",
    "terra/core/math/quat.h",
    "terra/core/math/vec.h",
    "terra/core/memory.h",
    "terra/core/parallel.h",
    "terra/core/platform.h",
    "terra/core/profile.h",
    "terra/core/rng.h",
    "terra/core/time.h",
    "terra/core/version.h",
}
EXPECTED_NOTICES = (
    "LICENSE",
    "NOTICE",
    "THIRD_PARTY_NOTICES.md",
    "third_party/xxhash/LICENSE",
    "third_party/musl/COPYRIGHT",
)
SHA40 = re.compile(r"^[0-9a-f]{40}$")


def fail(message):
    raise SystemExit(f"FAIL: {message}")


def run(cmd, *, check=True, echo=False):
    cmd = [str(x) for x in cmd]
    print("+", " ".join(cmd), flush=True)
    result = subprocess.run(
        cmd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if echo and result.stdout:
        print(result.stdout, end="" if result.stdout.endswith("\n") else "\n")
    if check and result.returncode != 0:
        if not echo and result.stdout:
            print(result.stdout)
        fail(f"command failed ({result.returncode}): {' '.join(cmd)}")
    return result


def expect_failure(label, cmd, needles):
    result = run(cmd, check=False)
    if result.returncode == 0:
        print(result.stdout)
        fail(f"{label}: configure unexpectedly succeeded")
    for needle in needles:
        if needle not in result.stdout:
            print(result.stdout)
            fail(f"{label}: expected {needle!r} in configure output")
    print(f"PASS {label}: rejected")


def normalize(text):
    return text.replace("\\", "/").lower()


def contracted_supported():
    machine = platform.machine().lower()
    if sys.platform == "win32":
        if machine not in ("amd64", "x86_64"):
            return False
        try:
            return bool(
                ctypes.windll.kernel32.IsProcessorFeaturePresent(40))
        except Exception:
            return False
    if sys.platform.startswith("linux"):
        try:
            text = Path("/proc/cpuinfo").read_text(
                encoding="utf-8", errors="ignore")
        except OSError:
            return False
        return re.search(r"\bfma\b", text.lower()) is not None
    if sys.platform == "darwin":
        try:
            out = subprocess.check_output(
                ["sysctl", "-n", "machdep.cpu.leaf7_features"], text=True)
        except Exception:
            return False
        return "fma" in out.lower().split()
    return False


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--prefix", required=True, type=Path)
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--revision", required=True)
    parser.add_argument("--cmake", default="cmake")
    args = parser.parse_args()

    prefix = args.prefix.resolve()
    work = args.work.resolve()

    if not SHA40.fullmatch(args.revision):
        fail("--revision must be a full lowercase 40-character SHA")
    if not prefix.is_dir():
        fail(f"installed prefix does not exist: {prefix}")
    if work == prefix or work in prefix.parents or prefix in work.parents:
        fail("--work and --prefix must be disjoint")
    if work.exists():
        if not work.is_dir() or any(work.iterdir()):
            fail("--work must be a new or empty directory")
    else:
        work.mkdir(parents=True)

    script_dir = Path(__file__).resolve().parent
    source_root = Path(__file__).resolve().parents[2]

    client_src = work / "client-src"
    client_src.mkdir()
    for name in ("CMakeLists.txt", "numeric.cpp", "executor.cpp"):
        src = script_dir / name
        if not src.is_file():
            fail(f"missing package test source: {src}")
        shutil.copy2(src, client_src / name)

    config_matches = sorted(
        prefix.glob("lib*/cmake/TerraCore/TerraCoreConfig.cmake"))
    if len(config_matches) != 1:
        fail(f"expected one TerraCoreConfig.cmake, found {len(config_matches)}")
    config_dir = config_matches[0].parent
    if not (config_dir / "TerraCoreConfigVersion.cmake").is_file():
        fail("TerraCoreConfigVersion.cmake is missing")
    if not list(config_dir.glob("TerraCoreTargets*.cmake")):
        fail("TerraCoreTargets files are missing")

    archives = sorted(
        p for p in prefix.rglob("*")
        if p.is_file() and p.name in ("terra_core.lib", "libterra_core.a"))
    if len(archives) != 1:
        fail(f"expected one installed archive, found {len(archives)}")
    archive = archives[0]

    include_root = prefix / "include"
    header_root = include_root / "terra/core"
    if not header_root.is_dir():
        fail("installed header directory is missing")
    headers = {
        p.relative_to(include_root).as_posix()
        for p in header_root.rglob("*.h")
    }
    if headers != EXPECTED_HEADERS:
        fail(
            "installed header set differs: "
            f"missing={sorted(EXPECTED_HEADERS - headers)} "
            f"extra={sorted(headers - EXPECTED_HEADERS)}")
    if (header_root / "build_version.h").exists():
        fail("generated private build_version.h was installed")
    if (include_root / "terra/version.h").exists():
        fail("legacy terra/version.h was installed")

    notices = sorted(prefix.rglob("THIRD_PARTY_NOTICES.md"))
    if len(notices) != 1:
        fail(f"expected one installed THIRD_PARTY_NOTICES.md, found {len(notices)}")
    doc_dir = notices[0].parent
    for rel in EXPECTED_NOTICES:
        if not (doc_dir / rel).is_file():
            fail(f"installed notice is missing: {rel}")

    forbidden = {
        normalize(str(source_root)),
        normalize(str(prefix)),
        "src/core/include",
        "src/core/src",
    }
    for cmake_file in sorted(config_dir.glob("*.cmake")):
        text = normalize(cmake_file.read_text(encoding="utf-8"))
        for needle in forbidden:
            if needle and needle in text:
                fail(f"{cmake_file.name} contains forbidden path/path fragment {needle!r}")

    do_contract = contracted_supported()
    print(f"contracted probe supported: {do_contract}")

    def configure_args(build, *, pkg_prefix=prefix, expected=args.revision,
                       version="0.1.0", extra=()):
        return [
            args.cmake,
            "-S", client_src,
            "-B", build,
            "-DCMAKE_BUILD_TYPE=Release",
            "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
            f"-DCMAKE_PREFIX_PATH={pkg_prefix}",
            "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF",
            "-DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF",
            f"-DTERRA_PACKAGE_VERSION={version}",
            f"-DTERRA_PACKAGE_EXPECTED_REVISION={expected}",
            f"-DTERRA_PACKAGE_CONTRACTED_SUPPORTED={'ON' if do_contract else 'OFF'}",
            *extra,
        ]

    empty_prefix = work / "empty-prefix"
    empty_prefix.mkdir()
    expect_failure(
        "missing Core",
        configure_args(work / "missing-core", pkg_prefix=empty_prefix),
        ["Could not find a package configuration file", "TerraCore"])

    expect_failure(
        "incorrect version",
        configure_args(work / "wrong-version", version="0.2.0"),
        ["TerraCore", "0.2.0", "version"])

    zero_sha = "0" * 40
    expect_failure(
        "incorrect revision",
        configure_args(work / "wrong-revision", expected=zero_sha),
        ["Unexpected Core revision"])

    def preexisting(kind):
        return [
            f"-DTERRA_PACKAGE_PREEXISTING={kind}",
            "-DTERRA_PACKAGE_CONFIGURE_ONLY=ON",
        ]

    run(configure_args(
        work / "existing-matching", extra=preexisting("matching")))
    print("PASS existing matching targets reused")

    expect_failure(
        "incompatible existing version",
        configure_args(
            work / "existing-wrong-version",
            extra=preexisting("wrong-version")),
        ["existing Terra::core", "target has version", "9.9.9"])

    expect_failure(
        "incompatible existing revision",
        configure_args(
            work / "existing-wrong-revision",
            extra=preexisting("wrong-revision")),
        ["existing Terra::core", "target has revision"])

    expect_failure(
        "incomplete existing target set",
        configure_args(
            work / "existing-partial",
            extra=preexisting("partial")),
        ["incompatible existing target set"])

    client_build = work / "client"
    run(configure_args(client_build), echo=True)

    cache_text = (client_build / "CMakeCache.txt").read_text(
        encoding="utf-8", errors="ignore")
    cache_match = re.search(
        r"^TerraCore_DIR(?::[^=]*)?=(.*)$", cache_text, re.MULTILINE)
    if not cache_match:
        fail("TerraCore_DIR is missing from client CMakeCache.txt")
    cache_dir = Path(cache_match.group(1).strip()).resolve()
    if cache_dir != config_dir.resolve():
        fail(
            f"TerraCore_DIR resolved to {cache_dir}, expected {config_dir}")

    compile_commands_path = client_build / "compile_commands.json"
    if not compile_commands_path.is_file():
        fail("client compile_commands.json is missing")
    entries = json.loads(
        compile_commands_path.read_text(encoding="utf-8"))

    def command_for(entry):
        if "command" in entry:
            return entry["command"]
        return " ".join(entry.get("arguments", []))

    def entries_for(target):
        needle = f"/{target}.dir/"
        matches = []
        for entry in entries:
            output = "/" + normalize(entry.get("output", ""))
            if needle in output:
                matches.append(command_for(entry))
        return matches

    prefix_include = normalize(str(prefix / "include"))
    source_root_norm = normalize(str(source_root))
    for entry in entries:
        command = normalize(command_for(entry))
        if prefix_include not in command:
            fail(
                f"compile command does not use installed include path: "
                f"{entry.get('file')}")
        if source_root_norm in command:
            fail(
                f"compile command uses producer source tree: "
                f"{entry.get('file')}")

    header_targets = set()
    for entry in entries:
        output = "/" + normalize(entry.get("output", ""))
        match = re.search(r"/(header_[^/]+)\.dir/", output)
        if match:
            header_targets.add(match.group(1))
    if len(header_targets) != 21:
        fail(f"expected 21 independent header targets, found {len(header_targets)}")

    strict_entries = entries_for("terra_package_numeric")
    if len(strict_entries) != 1:
        fail(f"expected one strict numeric compile line, found {len(strict_entries)}")
    strict_cmd = normalize(strict_entries[0])
    if "/fp:precise" in strict_cmd:
        if "/fp:fast" in strict_cmd or "/fp:contract" in strict_cmd:
            fail("strict numeric compile line has incompatible MSVC FP flags")
    elif ("-fno-fast-math" in strict_cmd and
          "-ffp-contract=off" in strict_cmd):
        if "-ffast-math" in strict_cmd or "-ffp-contract=fast" in strict_cmd:
            fail("strict numeric compile line has incompatible GCC/Clang FP flags")
    else:
        fail(f"strict numeric compile line is missing strict FP flags: {strict_cmd}")

    if do_contract:
        contract_entries = entries_for("terra_package_numeric_contracted")
        if len(contract_entries) != 1:
            fail(
                "expected one contracted numeric compile line, "
                f"found {len(contract_entries)}")
        contract_cmd = normalize(contract_entries[0])
        if "/fp:contract" in contract_cmd:
            if "/arch:avx2" not in contract_cmd:
                fail("contracted MSVC client is missing /arch:AVX2")
            if "/fp:fast" in contract_cmd or "/fp:strict" in contract_cmd:
                fail("contracted MSVC client has incompatible FP flags")
        elif "-ffp-contract=fast" in contract_cmd:
            if "-mfma" not in contract_cmd:
                fail("contracted GCC/Clang client is missing -mfma")
            if "-ffp-contract=off" in contract_cmd:
                fail("contracted GCC/Clang client also has -ffp-contract=off")
        else:
            fail(
                f"contracted numeric compile line is missing contraction flags: "
                f"{contract_cmd}")

    default_exec_entries = entries_for("terra_package_executor")
    if len(default_exec_entries) != 1:
        fail("expected one default executor compile line")
    default_exec_cmd = normalize(default_exec_entries[0])
    if "/gr-" in default_exec_cmd or "-fno-rtti" in default_exec_cmd:
        fail("default executor client unexpectedly disables RTTI")

    virtual_exec_entries = entries_for("terra_package_executor_virtual_only")
    if len(virtual_exec_entries) != 1:
        fail("expected one virtual-only executor compile line")
    virtual_exec_cmd = normalize(virtual_exec_entries[0])
    if "/gr-" not in virtual_exec_cmd and "-fno-rtti" not in virtual_exec_cmd:
        fail("virtual-only executor client does not disable RTTI")

    run([args.cmake, "--build", client_build, "--parallel"])
    print("PASS package client build")

    ctest = shutil.which("ctest")
    if not ctest:
        fail("ctest was not found on PATH")
    test_result = run(
        [ctest, "--test-dir", client_build, "--output-on-failure"],
        echo=True)
    expected_tests = 4 if do_contract else 3
    total_match = re.search(
        r"100% tests passed.*out of (\d+)", test_result.stdout)
    if (not total_match or
            int(total_match.group(1)) != expected_tests or
            "tests failed" in test_result.stdout):
        fail("package client CTest result is incomplete or failing")
    print(f"PASS package clients: {expected_tests} tests")

    expect_failure(
        "stale cache reuse with wrong revision",
        configure_args(client_build, expected=zero_sha),
        ["Unexpected Core revision"])

    print(
        f"PASS package check: {len(headers)} headers, "
        f"{expected_tests} client tests, archive={archive}, "
        "identity and stale-cache scenarios")


if __name__ == "__main__":
    main()
