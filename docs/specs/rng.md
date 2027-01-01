# Random streams

The internal header terra/core/rng.h defines deterministic procedural sampling. Use stable labels and indices. Each mutable generator belongs to one logical task. Do not share a sequence across workers or use a thread ID as a key.

SplitMix64 increments its state by kGoldenGamma before mixing. rand_u64(key, i) returns the same word at zero-based index i with unsigned wraparound. Derive a key by mixing the parent, then applying hash_combine with hash_string(label) and finally the unsigned index, including zero.

Xoshiro256ss uses four sequential SplitMix64 words. Both generators return the high half of a fresh 64-bit word for next_u32. Jump distances are 2^128 and 2^192. Bounded sampling uses multiply-and-reject on [0, bound). Float draws use the upper 24 or 53 bits on [0, 1). Bernoulli consumes one word and compares the double draw with p. Shuffle uses descending Fisher–Yates with uniform_u64. Bounds must be positive and p must be in [0, 1].

Box–Muller uses 1 minus the first draw and 2π times the second. The public normal_pair(rng) consumes two uniforms and uses terra::math::sqrt, log, cos and sin. The math.normal golden checks both results in order.

Four F5 entries in tests/data/golden/generator-v0/rng.txt cover the streams and helpers. Exact reference vectors, reduced-width counting and forced retries supplement the sweep. Initial performance targets are 2 ns per rand_u64 and per next_u64 on the reference machine.

## M0 timing

On a Linux x64 AMD EPYC 9V74 VM, GCC 14.2 Release and Google Benchmark 1.9.1, the median CPU time over three runs at 0.03 s minimum was 1.15 ns
for bench_counter and 1.23 ns for bench_xoshiro. These include benchmark barriers and are informational. Remeasure on the reference machine.
