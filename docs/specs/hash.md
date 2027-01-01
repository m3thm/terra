# Hashing

Internal entry point terra/core/hash.h. Arithmetic wraps modulo 2⁶⁴. Apply the SplitMix64 finalizer without advancing state. Combine with mix64((h XOR v) + 0x9e3779b97f4a7c15). Mix the key first and combine each signed coordinate converted to uint64_t in x, y, z order. Omit z for 2D. Labels are case-sensitive unsigned bytes processed with FNV-1a 64 then mix64. Unit samples keep the top 53 or 24 bits and scale into [0, 1).

Use unseeded XXH3-128 v0.8.3 over canonical bytes. Display high then low halves as 32 lowercase hex digits. Streaming digest is repeatable, reset clears the state, and chunk boundaries do not affect the result.

Linux x64 GCC 14 verification on the fixed corpus measured maximum mix64 flip deviation 880/262144, chi-square 212.941 and 239.301 on 512² and 64³ cells, and zero duplicate hashes within each block. The high-byte normalized neighbor moment was below 0.01 in absolute value on every tested axis. See tests/data/golden/generator-v0/hash.txt for the sweep. Performance benchmarks begin in F4.

## Performance baseline — F4

Measured on 2026-12-22 using Google Benchmark 1.9.4.

### Environment

- OS: Windows x64
- Compiler: MSVC 19.52
- Build: Release
- Logical processors: 16
- Reported CPU frequency: 2918 MHz
- Repetitions: 10
- Reference metric: Median CPU time

### Results

| Operation | Target | Median | Mean | CV |
|---|---:|---:|---:|---:|
| mix64 | 2.00 ns | 2.12 ns | 2.11 ns | 1.90% |
| hash_cell (3D) | 6.00 ns | 3.45 ns | 3.43 ns | 1.84% |

The spatial hash meets its initial performance target.
Integer mixing exceeds its target by approximately 6%.

Both measurements are informational. Optimization is
deferred until representative generation workloads
are available.

Future comparisons should use equivalent hardware,
compiler settings and benchmark configurations.
