#include "terra/core/hash.h"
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

BENCHMARK(bench_mix);
BENCHMARK(bench_cell);
} // namespace
