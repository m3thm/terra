"""Terra F1 line-based checks. Run from any directory with Python 3.9+."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
FIX = ROOT / "tests/lint_fixtures"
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

def scan(path):
    text = path.read_text(encoding="utf-8-sig")
    cmake = path.name == "CMakeLists.txt" or path.suffix == ".cmake"
    unordered = re.search(r"\bunordered_(?:multi)?(?:map|set)\b", text)
    clock = path.name in ("time.h", "time.cpp") and "core" in path.parts
    for n, raw in enumerate(text.splitlines(), 1):
        if re.search(r"// terra-det-allow\(\s*[^\s)]+[^)]*\)\s*$", raw):
            continue
        line = raw.split("#" if cmake else "//", 1)[0]
        for name, (pattern, _) in RULES.items():
            if (name == "flags") != cmake:
                continue
            if (name == "iteration" and not unordered) or (name == "time" and clock):
                continue
            if re.search(pattern, line):
                yield name, n

def main():
    if sys.argv[1:] == ["--init"]:
        FIX.mkdir(parents=True, exist_ok=True)
        for name, (_, sample) in RULES.items():
            path = FIX / (name + (".cmake" if name == "flags" else ".txt"))
            if not path.exists():
                path.write_text(sample + "\n", encoding="utf8")
        return 0
    if sys.argv[1:] == ["--test"]:
        for name in RULES:
            path = FIX / (name + (".cmake" if name == "flags" else ".txt"))
            if name not in {rule for rule, _ in scan(path)}:
                sys.exit(f"Missed {name} fixture")
        print(f"{len(RULES)} negative fixtures passed")
        return 0
    if sys.argv[1:]:
        sys.exit("Use --init, --test or no arguments")
    errors = 0
    for base in ("src", "include", "cmake", "bench", "fuzz", "tests", "tools", "examples", "CMakeLists.txt"):
        root = ROOT / base
        for path in ([root] if root.is_file() else root.rglob("*")):
            if not path.is_file() or FIX in path.parents:
                continue
            build_file = path.name == "CMakeLists.txt" or path.suffix == ".cmake"
            if not build_file and (base not in ("src", "include") or
                                   path.suffix not in (".cpp", ".h", ".hpp", ".inl", ".cc", ".c")):
                continue
            for rule, n in scan(path):
                print(f"{path.relative_to(ROOT)}:{n}: {rule}")
                errors += 1
    print(f"{errors} determinism violations")
    return int(errors != 0)

if __name__ == "__main__":
    sys.exit(main())
