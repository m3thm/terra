"""Terra determinism checks. Run from any directory with Python 3.9+."""
import argparse
from pathlib import Path
import re
import sys

SCRIPT_DIR = Path(__file__).resolve().parent
FIX = SCRIPT_DIR / "lint_fixtures"
RULES = {
    "math": (r"(?<![\w:])(?:(?:std)?::)?(?:a?(?:sin|cos|tan)h?|atan2|sincos|exp(?:2|m1)?|"
             r"log(?:1p|2|10|b)?|pow|cbrt|hypot|erfc?|[tl]gamma|fma|fmod|remainder|"
             r"remquo|rint|nearbyint|l{0,2}(?:round|rint)|modf|fdim|fmin|fmax|ilogb|scalbln|nan|nextafter|nexttoward)[fl]?\s*\(",
             "std::sin(x);"),
    "type": (r"\b(?:long\s+double|_Float128|__float128)\b", "long double x;"),
    "random": (r'[<"]random[>"]|\b(?:rand|srand|random_device|mt19937(?:_64)?)\b', "#include <random>"),
    "time": (r"\btime\s*\(|std::chrono\b", "std::chrono::steady_clock::now();"),
    "hash": (r"\bstd::hash\b", "std::hash<int> h;"),
    "iteration": (r"\bfor\s*\([^;]*\s*:(?!:)|\b(?:c?r?begin|c?r?end)\s*\(",
                  "std::unordered_set<int> s; for (int i : s) {}"),
    "sort": (r"\bstd::(?:ranges::)?(?:sort|nth_element)\b", "std::sort(a,b);"),
    "parallel": (r"std::execution\b|#\s*pragma\s+omp\b", "#pragma omp parallel"),
    "atomic": (r"\b(?:atomic_)?fetch_(?:add|sub)(?:_explicit)?\b|atomic(?:_ref)?\s*<\s*(?:float|double)\b",
               "std::atomic<double> x;"),
    "throw": (r"\bthrow\b", "throw 1;"),
    "flags": (r"(?i)-ffast-math|-Ofast|-ffp-contract=(?:fast|on)|-mfma|-march=native|"
              r"/arch:AVX2|/fp:(?:fast|contract)", "add_compile_options(-ffast-math)"),
}

CODE = {".c", ".cc", ".cpp", ".h", ".hpp", ".inl"}
INACTIVE_TEST_FILES = {
    "tests/support/config_fixture.h",
    "tests/support/config_sweep.cpp",
    "tests/bench/config_bench.cpp",
    "tests/fuzz/config.cpp",
}


def valid_root(root):
    return all(p.exists() for p in (
        root / "CMakeLists.txt",
        root / "include/terra/core",
        root / "src/CMakeLists.txt",
        root / "src/cmake/TerraModule.cmake",
        root / "tests/CMakeLists.txt",
    ))


def is_build(path):
    return (path.name == "CMakeLists.txt" or path.suffix == ".cmake"
            or path.name.endswith(".cmake.in"))


def scan(path, allow_flags=True):
    text = path.read_text(encoding="utf-8-sig")
    cmake = path.name == "CMakeLists.txt" or path.suffix == ".cmake" or path.name.endswith(".cmake.in")
    unordered = re.search(r"\bunordered_(?:multi)?(?:map|set)\b", text)
    clock = path.name in ("time.h", "time.cpp") and "core" in path.parts
    for n, raw in enumerate(text.splitlines(), 1):
        if re.search(r"// terra-det-allow\(\s*[^\s)]+[^)]*\)\s*$", raw):
            continue
        line = raw.split("#" if cmake else "//", 1)[0]
        for name, (pattern, _) in RULES.items():
            if (name == "flags") != cmake:
                continue
            if name == "flags" and not allow_flags:
                continue
            if (name == "iteration" and not unordered) or (name == "time" and clock):
                continue
            if re.search(pattern, line):
                yield name, n


def production_files(root):
    headers_root = root / "include/terra/core"
    headers = sorted(
        p for p in headers_root.rglob("*")
        if p.is_file() and p.suffix in (".h", ".hpp", ".inl")
    ) if headers_root.is_dir() else []
    code = []
    build = []
    root_cmake = root / "CMakeLists.txt"
    if root_cmake.is_file():
        build.append(root_cmake)
    src_root = root / "src"
    if src_root.is_dir():
        for p in sorted(src_root.rglob("*")):
            if not p.is_file():
                continue
            rel = p.relative_to(root)
            if len(rel.parts) >= 2 and rel.parts[1] in ("api", "config"):
                continue
            if p.suffix in CODE:
                code.append(p)
            elif is_build(p):
                build.append(p)
    return headers, code, build


def test_files(root):
    code = []
    build = []
    tests_root = root / "tests"
    if not tests_root.is_dir():
        return code, build
    for p in sorted(tests_root.rglob("*")):
        if not p.is_file():
            continue
        posix = p.relative_to(root).as_posix()
        if posix.startswith("tests/api/") or posix.startswith("tests/config/"):
            continue
        if posix in INACTIVE_TEST_FILES:
            continue
        if posix.startswith("tests/tools/lint_fixtures/"):
            continue
        allow_flags = not posix.startswith("tests/package/")
        if is_build(p):
            build.append((p, allow_flags))
    return code, build


def run_fixtures():
    for name in RULES:
        path = FIX / (name + (".cmake" if name == "flags" else ".txt"))
        if not path.is_file():
            sys.exit(f"Missing fixture {path}")
        if name not in {rule for rule, _ in scan(path)}:
            sys.exit(f"Missed {name} fixture")
    print(f"{len(RULES)} negative fixtures passed")
    return 0


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path)
    parser.add_argument("--init", action="store_true")
    parser.add_argument("--test", action="store_true")
    args = parser.parse_args()

    if args.init:
        FIX.mkdir(parents=True, exist_ok=True)
        for name, (_, sample) in RULES.items():
            path = FIX / (name + (".cmake" if name == "flags" else ".txt"))
            if not path.exists():
                path.write_text(sample + "\n", encoding="utf8")
        return 0
    if args.test:
        return run_fixtures()

    root = (args.source or SCRIPT_DIR.parents[1]).resolve()
    if not valid_root(root):
        sys.exit(f"Invalid Terra source root: {root}")

    headers, code, build = production_files(root)
    sources = [p for p in code if p.suffix in (".c", ".cc", ".cpp")]
    if not headers or not sources:
        sys.exit("No production headers or sources found; refusing empty scan")

    test_code, test_build = test_files(root)
    errors = 0

    def check(path, allow_flags=True):
        nonlocal errors
        for rule, n in scan(path, allow_flags):
            print(f"{path.relative_to(root).as_posix()}:{n}: {rule}")
            errors += 1

    for path in headers + code + build:
        check(path)
    for path, allow_flags in test_code + test_build:
        check(path, allow_flags)

    print(f"Scanned {len(headers)} production headers, {len(sources)} production sources, "
          f"{len(code)} implementation files, {len(test_code) + len(test_build)} test/tool files")
    print(f"{errors} determinism violations")
    return int(errors != 0)


if __name__ == "__main__":
    sys.exit(main())
