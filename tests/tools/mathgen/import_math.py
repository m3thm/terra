"""Rebuild Terra's scalar C++20 ports from a checksum-locked musl archive."""
import argparse
import hashlib
from pathlib import Path
import re
import shutil
import sys
import tarfile

DIGEST = "83ff394502d1c334b040ea9bc66ec48bba453585e25b05f4bde3741d8245d883"
COMMIT = "0784374d561435f7c787a555aeab8ede699ed298"


def default_root():
    return Path(__file__).resolve().parents[3]


def valid_root(root):
    return all(p.exists() for p in (
        root / "CMakeLists.txt",
        root / "src/CMakeLists.txt",
        root / "src/detmath/port.h",
        root / "third_party/musl/COPYRIGHT",
    ))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--staging", type=Path, default=None)
    parser.add_argument("--source", type=Path, default=None)
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()

    root = (args.source or default_root()).resolve()
    if not valid_root(root):
        raise SystemExit(f"Invalid Terra source root: {root}")
    archive = args.archive.resolve()
    if not archive.is_file():
        raise SystemExit(f"Missing musl archive: {archive}")
    if hashlib.sha256(archive.read_bytes()).hexdigest() != DIGEST:
        raise SystemExit("Wrong musl archive. Check the tag and URL.")

    staging = (args.staging if args.staging is not None
               else root / "build/mathgen-staging").resolve()
    if (staging == root or staging == root / "src" or staging == root / "third_party"
            or (root / "src") in staging.parents or (root / "third_party") in staging.parents):
        raise SystemExit("Staging directory must not overlap source or third_party")
    if staging.exists():
        shutil.rmtree(staging)
    out = staging / "src/detmath"
    out.mkdir(parents=True)
    license_dir = staging / "third_party/musl"
    license_dir.mkdir(parents=True)

    tar = tarfile.open(archive)

    def read(name):
        return tar.extractfile("musl-1.2.5/" + name).read().decode()

    functions = "sin cos tan asin acos atan atan2 exp exp2 log log2 pow hypot cbrt".split()
    kernels = "__sin __cos __tan __rem_pio2 __rem_pio2_large".split()
    tables = ["exp", "log", "log2", "pow"]
    notices = [read("COPYRIGHT")]

    def source(file):
        s = read("src/math/" + file)
        i = s.index("#include") if file.endswith(".c") else s.index("#ifndef")
        header = s[:i].strip()
        notices.append(file + "\n" + header)
        note = "// musl v1.2.5 src/math/" + file + " @ " + COMMIT + "\n"
        note += "// License: musl MIT or upstream notice below. See third_party/musl/COPYRIGHT.\n"
        note += "// Terra port: namespace, binary64 non-FMA path, bit casts, explicit widths,\n"
        note += "// hex constants, constexpr data, C++ syntax, no explicit FP flag or errno logic.\n"
        note += "\n".join("// " + line for line in header.splitlines()) + "\n"
        body = re.sub(r"/\*.*?\*/|//[^\n]*", "", s[i:], flags=re.S)
        body = re.sub(r"(?m)^#include.*$", "", body)
        body = re.sub(r"#if FLT_EVAL_METHOD==0.*?#endif", "#define EPS DBL_EPSILON", body, flags=re.S)
        body = re.sub(r"#if LDBL_MAX_EXP.*?#endif", "", body, flags=re.S)
        body = re.sub(r"#if !__FP_FAST_FMA\n(.*?)#endif", r"\1", body, flags=re.S)
        body = re.sub(r"#if (?:__FP_FAST_FMA|TOINT_INTRINSICS|EXP_USE_TOINT_NARROW|FLT_EVAL_METHOD >)[^\n]*\n.*?#else\n(.*?)#endif", r"\1", body, flags=re.S)
        body = re.sub(r"(?m)^#(?:ifndef|endif|define _\w+_H).*$", "", body)
        body = re.sub(r"\b__(\w+)", r"kernel_\1", body)
        body = re.sub(r"\b(" + "|".join(functions) + r")\s*\(", r"det_\1(", body)
        body = re.sub(r"(?<![\w.])(?:\d+\.\d*|\.\d+)(?:[eE][-+]?\d+)?(?![\w.])",
                      lambda m: float(m[0]).hex(), body)
        body = re.sub(r"(0x[0-9a-f.]+p[+-]?\d+)f\b", r"\1", body)
        body = body.replace("static const ", "static constexpr ").replace("double_t", "double")
        return note, body

    for name in tables:
        note, h = source(name + "_data.h")
        note2, s = source(name + "_data.c")
        h = h.replace("extern hidden const struct", "struct")
        h = re.sub(r"} kernel_\w+;", "};", h)
        if name == "exp":
            h = h.replace("\tdouble shift;", "").replace("double negln2loN;", "double negln2loN;\n double shift;")
        if name in ("log", "log2"):
            h = re.sub(r"(\s*double poly\[.*?;)(\s*double poly1\[.*?;)", r"\2\1", h)
        s = s.replace("const struct ", "inline constexpr struct ")
        s = re.sub(r"(?m)^\.\w+\s*=\s*", "", s)
        (out / (name + "_data.h")).write_bytes(
            (note + note2 + "#pragma once\n#include <cstdint>\nnamespace terra::math::impl {\n"
             + h + s + "\n#undef N\n#undef A\n}\n").encode())

    for name in functions + kernels:
        note, s = source(name + ".c")
        includes = '#include "port.h"\n'
        for table in (["exp", "pow"] if name == "pow" else ["exp"] if name == "exp2"
                      else [name] if name in tables else []):
            includes += '#include "' + table + '_data.h"\n'
        s = s.replace("union {double f; uint64_t i;} u = {x};", "uint64_t u = asuint64(x);")
        s = s.replace("union {double f; uint64_t i;} ux = {x}, uy = {y}, ut;",
                      "uint64_t ux=asuint64(x),uy=asuint64(y),ut;")
        s = re.sub(r"u\.f = (.*?);", r"u = asuint64(\1);", s)
        s = re.sub(r"\b(u[xy]?)\.f", r"asdouble(\1)", s)
        s = re.sub(r"\b(u[xy]?)\.i", r"\1", s)
        s = re.sub(r"if \(ix < 0x00100000\)\s*FORCE_EVAL\(.*?;", "", s)
        s = re.sub(r"(FORCE_EVAL|fp_force_eval)\(.*?;", "", s)
        s = re.sub(r"if \(WANT_ROUNDING\)\s*return .*?;\s*else", "", s, flags=re.S)
        s = re.sub(r"if \(WANT_ROUNDING && y == .*?\)\s*y = .*?;", "", s)
        s = s.replace("WANT_ROUNDING && ", "").replace("WANT_ROUNDING ?", "false ?")
        s = re.sub(r"false \? 0x1\.0+p\+0 \+ x : ", "", s)
        s = re.sub(r"issignaling_inline\(\w\) \? x \+ y : ", "", s)
        s = s.replace("fp_barrier(1 / x2)", "std::copysign(x2 == 0 ? inf : 0.0,x2)")
        s = s.replace("0/(x-x)", "canonical_nan_f64()").replace("INFINITY", "inf")
        s = re.sub(r"return x\s*-\s*x;", "return canonical_nan_f64();", s)
        s = s.replace("ix-0x3ff00000 | lx", "(ix-0x3ff00000) | lx")
        s = s.replace("int big, sign;", "int big, sign=0;").replace("fq[20],q[20]", "fq[20]{},q[20]{}")
        dest = name.replace("__", "kernel_")
        (out / (dest + ".cpp")).write_bytes(
            (note + includes + "namespace terra::math::impl {\n" + s + "\n}\n").encode())

    (license_dir / "COPYRIGHT").write_bytes(("\n\n".join(notices).rstrip() + "\n").encode())
    tar.close()

    cpp_files = [out / (n.replace("__", "kernel_") + ".cpp") for n in functions + kernels]
    header_files = [out / (n + "_data.h") for n in tables]
    for path in cpp_files + header_files:
        text = "\n".join(line.rstrip() for line in path.read_text().splitlines())
        text = re.sub(r"\n{3,}", "\n\n", text)
        path.write_bytes(("// clang-format off\n" + text.strip() + "\n// clang-format on\n").encode())

    targets = [(p, root / "src/detmath" / p.name) for p in cpp_files + header_files]
    targets.append((license_dir / "COPYRIGHT", root / "third_party/musl/COPYRIGHT"))
    diffs = [repo for staged, repo in targets
             if not repo.is_file() or staged.read_bytes() != repo.read_bytes()]
    if diffs:
        print("Regenerated files differ:")
        for repo in diffs:
            print(" ", repo.relative_to(root).as_posix())
        if not args.apply:
            print(f"Staging kept at {staging}; rerun with --apply to replace source files.")
            return 1
        for staged, repo in targets:
            repo.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(staged, repo)
        print(f"Replaced {len(targets)} files under {root}")
        return 0
    print(f"PASS: {len(targets)} generated files match staging at {staging}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
