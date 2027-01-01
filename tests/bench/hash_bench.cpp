#include "terra/core/hash.h"
#include "terra/core/math/dd.h"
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
MATH_BENCH(tan, terra::math::tan(x));
MATH_BENCH(asin, terra::math::asin(x));
MATH_BENCH(acos, terra::math::acos(x));
MATH_BENCH(exp2, terra::math::exp2(x));
MATH_BENCH(log2, terra::math::log2(x));
MATH_BENCH(cbrt, terra::math::cbrt(x));
MATH_BENCH(atan2, terra::math::atan2(x, 1.25));
MATH_BENCH(hypot, terra::math::hypot(x, 1.25));
MATH_BENCH(abs, terra::math::abs(x));
MATH_BENCH(floor, terra::math::floor(x));
MATH_BENCH(ceil, terra::math::ceil(x));
MATH_BENCH(trunc, terra::math::trunc(x));
MATH_BENCH(copysign, terra::math::copysign(x, -1.0));
MATH_BENCH(scalbn, terra::math::scalbn(x, 4));
MATH_BENCH(ldexp, terra::math::ldexp(x, 4));
MATH_BENCH(frexp, [](double v) {
    int e = 0;
    auto m = terra::math::frexp(v, &e);
    benchmark::DoNotOptimize(e);
    return m;
}(x));
MATH_BENCH(min, terra::math::min(x, 0.75));
MATH_BENCH(max, terra::math::max(x, 0.75));
MATH_BENCH(clamp, terra::math::clamp(x, 0.0, 1.0));
MATH_BENCH(lerp, terra::math::lerp(0.25, 0.75, x));
MATH_BENCH(smoothstep, terra::math::smoothstep(x));
MATH_BENCH(smootherstep, terra::math::smootherstep(x));
MATH_BENCH(fract, terra::math::fract(x));
MATH_BENCH(wrap, terra::math::wrap(x, 0.25));
MATH_BENCH(deg_to_rad, terra::math::deg_to_rad(x));
MATH_BENCH(rad_to_deg, terra::math::rad_to_deg(x));
MATH_BENCH(sincos, terra::math::sincos(x));
MATH_BENCH(two_sum, terra::math::two_sum(x, 0.75));
MATH_BENCH(two_prod, terra::math::two_prod(x, 0.75));
MATH_BENCH(dd_add, terra::math::dd_add({x, 0.0}, {0.75, 0.0}));
MATH_BENCH(dd_mul, terra::math::dd_mul({x, 0.0}, {0.75, 0.0}));
MATH_BENCH(dd_to_double, terra::math::dd_to_double({x, 0x1p-55}));
#undef MATH_BENCH
} // namespace
