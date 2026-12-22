#include "golden.h"
#include "terra/core/rng.h"

namespace terra::test {
std::string splitmix_sweep() {
    GoldenRecorder g("rng.splitmix64");
    SplitMix64 rng(0);
    for (unsigned i = 0; i < 65536; ++i)
        g.add_u64(rng.next_u64());
    return g.finish("65536 seed-zero outputs");
}

std::string xoshiro_sweep() {
    GoldenRecorder g("rng.xoshiro256ss");
    Xoshiro256ss rng(0);
    for (unsigned i = 0; i < 65536; ++i)
        g.add_u64(rng.next_u64());
    return g.finish("65536 seed-zero outputs");
}

std::string counter_sweep() {
    GoldenRecorder g("rng.counter");
    constexpr auto key = derive_key(42, "planner.tectonics", 7);
    for (unsigned i = 0; i < 65536; ++i)
        g.add_u64(rand_u64(key, i));
    return g.finish("65536 indexed outputs");
}

std::string helpers_sweep() {
    GoldenRecorder g("rng.helpers");
    Xoshiro256ss rng(0);
    for (unsigned i = 0; i < 4096; ++i) {
        g.add_u64(uniform_u32(rng, 37));
        g.add_u64(uniform_u64(rng, 0x8000000000000001ULL));
        g.add_f64(uniform_f64(rng));
        g.add_f32(uniform_f32(rng));
        g.add_u64(bernoulli(rng, 0.25) ? 1U : 0U);
    }
    return g.finish("4096 mixed draws");
}
} // namespace terra::test
