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
