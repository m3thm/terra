"""Generate little-endian binary64 triples. Offline only, mpmath 1.3.0."""
from pathlib import Path
import argparse
import math
import random
import struct


def find_root(script=Path(__file__)):
    root = Path(script).resolve().parents[3]
    if not (root / "CMakeLists.txt").is_file() or not (root / "tests/data").is_dir():
        raise ValueError(f"Cannot locate Terra source root from {script}")
    return root


def resolve_output(root, override):
    return (override if override is not None else root / "tests/data/math.bin").resolve()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--count", type=int, default=2048)
    parser.add_argument("--output", type=Path, default=None)
    args = parser.parse_args()
    if args.count < 2048:
        parser.error("Use at least 2048 rows per function")

    from mpmath import mp
    mp.prec = 200
    path = resolve_output(find_root(), args.output)
    rng = random.Random(42)
    functions = dict(sin=mp.sin, cos=mp.cos, tan=mp.tan, asin=mp.asin, acos=mp.acos,
                     atan=mp.atan, atan2=mp.atan2, exp=mp.exp, exp2=lambda x: mp.power(2, x),
                     log=mp.log, log2=lambda x: mp.log(x, 2), pow=mp.power,
                     cbrt=lambda x: mp.sign(x) * mp.root(abs(x), 3), hypot=mp.hypot, sqrt=mp.sqrt)
    tiny = 2.0 ** -1074
    edges = [tiny, 2.0 ** -1022, 0.5, 1.0, 2.0, float.fromhex("0x1.fffffffffffffp1023")]

    def raw():
        while True:
            x = struct.unpack("<d", rng.getrandbits(64).to_bytes(8, "little"))[0]
            if math.isfinite(x) and x != 0:
                return x

    def inputs(name, i):
        x, y = raw(), raw()
        if i < len(edges):
            x = edges[i]
        elif i % 4 == 1:
            x = rng.uniform(-10, 10)
        if name in ("sin", "cos", "tan") and i % 4 == 2:
            x = float(rng.randint(1, 2 ** 24) * mp.pi / 2)
            x = math.nextafter(x, rng.choice([-math.inf, math.inf, x]))
        if name in ("asin", "acos"):
            x = x if abs(x) <= 1 else rng.uniform(-1, 1)
            if i % 8 == 3:
                x = rng.choice([-1, 1]) * (1 - 2.0 ** -rng.randint(1, 53))
        if name in ("exp", "exp2"):
            lo, hi = (-746, 710) if name == "exp" else (-1076, 1024)
            if not lo <= x <= hi or i % 2:
                x = rng.uniform(lo, hi)
        if name in ("log", "log2", "sqrt", "pow"):
            x = abs(x) or tiny
            if i % 5 == 2:
                x = 1 + rng.uniform(-0.05, 0.05)
        if name == "pow":
            y = rng.uniform(-2, 2) if i % 3 else rng.uniform(-80, 80)
            if i % 7 == 0:
                x, y = -rng.uniform(0.01, 10), float(rng.randint(-12, 12))
        if name in ("atan2", "hypot") and i % 3 == 1:
            y = rng.uniform(-10, 10)
        return (x, y) if name in ("pow", "atan2", "hypot") else (x,)

    def rounded(z):
        if abs(z) < mp.ldexp(1, -1022):
            return float(mp.nint(mp.ldexp(z, 1074))) * tiny
        return float(z)

    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("wb") as f:
        f.write(struct.pack("<I", args.count))
        for name, fn in functions.items():
            for i in range(args.count):
                xy = inputs(name, i)
                z = rounded(fn(*map(mp.mpf, xy)))
                f.write(struct.pack("<ddd", xy[0], xy[1] if len(xy) == 2 else 0.0, z))
    print(f"Wrote {args.count} rows per function to {path}")


if __name__ == "__main__":
    main()
