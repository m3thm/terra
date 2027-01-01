#include "terra/core/hash.h"
#include "terra/core/parallel.h"
#include <benchmark/benchmark.h>
#include <semaphore>

namespace {
void bench_parallel_dispatch(benchmark::State& state) {
    std::binary_semaphore done(0);
    terra::ThreadPool pool(1);
    if (pool.worker_count() != 1) {
        state.SkipWithError("worker unavailable");
        return;
    }
    for (auto _ : state) {
        pool.submit([](void* ctx) { static_cast<std::binary_semaphore*>(ctx)->release(); }, &done);
        done.acquire();
    }
}

void bench_parallel_blocks(benchmark::State& state) {
    constexpr std::int64_t n = 4096;
    const int workers = static_cast<int>(state.range(0));
    terra::ThreadPool pool(workers);
    if (pool.worker_count() != workers) {
        state.SkipWithError("worker unavailable");
        return;
    }
    for (auto _ : state) {
        terra::parallel_for(pool, 0, n, 1,
                            [](std::int64_t lo, std::int64_t) { benchmark::DoNotOptimize(lo); });
    }
    state.SetItemsProcessed(state.iterations() * n);
}

void bench_parallel_scale(benchmark::State& state) {
    constexpr std::int64_t n = 65536;
    const int workers = static_cast<int>(state.range(0));
    terra::ThreadPool pool(workers);
    if (pool.worker_count() != workers) {
        state.SkipWithError("worker unavailable");
        return;
    }
    terra::Buffer<std::uint64_t> data(static_cast<std::size_t>(n));
    auto values = data.span();
    for (auto _ : state) {
        terra::parallel_for(pool, 0, n, 256, [&](std::int64_t lo, std::int64_t hi) {
            for (auto i = lo; i < hi; ++i) {
                auto x = static_cast<std::uint64_t>(i);
                for (int round = 0; round < 64; ++round)
                    x = terra::mix64(x);
                values[static_cast<std::size_t>(i)] = x;
            }
        });
        benchmark::ClobberMemory();
    }
    state.SetItemsProcessed(state.iterations() * n);
}

BENCHMARK(bench_parallel_dispatch)->UseRealTime();
BENCHMARK(bench_parallel_blocks)->Arg(0)->Arg(1)->Arg(2)->Arg(7)->UseRealTime();
BENCHMARK(bench_parallel_scale)->Arg(0)->Arg(1)->Arg(2)->Arg(3)->Arg(7)->UseRealTime();
} // namespace
