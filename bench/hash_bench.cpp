#include "terra/core/hash.h"
#include "terra/core/rng.h"
#include <benchmark/benchmark.h>
namespace {
void bench_mix(benchmark::State& state) {
    std::uint64_t x = 42;
    for (auto _ : state) {
        auto result = terra::mix64(x++);
        benchmark::DoNotOptimize(result);
    }
}

void bench_cell(benchmark::State& state) {
    std::int64_t x = 0;
    for (auto _ : state) {
        auto result = terra::hash_cell(42, x, x + 1, x + 2);
        benchmark::DoNotOptimize(result);
        ++x;
    }
}

void bench_counter(benchmark::State& state) {
    const auto key = terra::derive_key(42, "terrain");
    std::uint64_t i = 0;
    for (auto _ : state) {
        auto result = terra::rand_u64(key, i++);
        benchmark::DoNotOptimize(result);
    }
}
void bench_xoshiro(benchmark::State& state) {
    terra::Xoshiro256ss rng(42);
    for (auto _ : state) {
        auto result = rng.next_u64();
        benchmark::DoNotOptimize(result);
    }
}
BENCHMARK(bench_counter);
BENCHMARK(bench_xoshiro);
BENCHMARK(bench_mix);
BENCHMARK(bench_cell);
} // namespace

namespace {
#define MATH_BENCH(name, expr)                                                                     \
    void bench_##name(benchmark::State& state) {                                                   \
        double x = 0.5;                                                                            \
        for (auto _ : state) {                                                                     \
            benchmark::DoNotOptimize(x);                                                           \
            auto y = (expr);                                                                       \
            benchmark::DoNotOptimize(y);                                                           \
            x += 0x1p-30;                                                                          \
        }                                                                                          \
    }                                                                                              \
    BENCHMARK(bench_##name)
MATH_BENCH(sin, terra::math::sin(x));
MATH_BENCH(cos, terra::math::cos(x));
MATH_BENCH(atan, terra::math::atan(x));
MATH_BENCH(exp, terra::math::exp(x));
MATH_BENCH(log, terra::math::log(x));
MATH_BENCH(pow, terra::math::pow(x, 1.25));
MATH_BENCH(sqrt, terra::math::sqrt(x));
#undef MATH_BENCH
} // namespace
