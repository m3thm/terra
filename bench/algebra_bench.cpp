#include "terra/core/math/mat.h"
#include <benchmark/benchmark.h>

namespace {
using namespace terra::math;
void bench_algebra_dot(benchmark::State& state) {
    Vec3d a{1, 2, 3}, b{4, 5, 6};
    for (auto _ : state) {
        benchmark::DoNotOptimize(a);
        benchmark::DoNotOptimize(b);
        auto value = dot(a, b);
        benchmark::DoNotOptimize(value);
    }
}
void bench_algebra_mat4(benchmark::State& state) {
    auto a = affine(axis_angle(Vec3d{1, 2, 3}, 0.5), Vec3d{1, 2, 3});
    auto b = transpose(a);
    for (auto _ : state) {
        benchmark::DoNotOptimize(a);
        benchmark::DoNotOptimize(b);
        auto value = a * b;
        benchmark::DoNotOptimize(value);
    }
}
BENCHMARK(bench_algebra_dot);
BENCHMARK(bench_algebra_mat4);
} // namespace
