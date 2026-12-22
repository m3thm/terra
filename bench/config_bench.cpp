#include "config_fixture.h"
#include <benchmark/benchmark.h>

namespace {
void bench_config_parse(benchmark::State& state) {
    const auto schema = terra::test::fixture();
    for (auto _ : state) {
        auto result = terra::config::parse(terra::test::demo_input, schema);
        if (!result) {
            state.SkipWithError("config rejected");
            break;
        }
        benchmark::DoNotOptimize(result.value());
    }
}
BENCHMARK(bench_config_parse);
} // namespace
