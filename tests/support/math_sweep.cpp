#include "golden.h"
#include "terra/core/math/dd.h"
#include "terra/core/rng.h"
#include <array>
#include <string>
#include <vector>
namespace terra::test {
namespace {
// Emit the same little-endian bytes in blocks even in unoptimized builds.
class MathRecorder {
    GoldenRecorder recorder;
    std::array<std::uint64_t, 512> block{};
    std::size_t used = 0;
    void flush() {
        recorder.add_bytes(std::as_bytes(std::span{block}.first(used)));
        used = 0;
    }

  public:
    explicit MathRecorder(std::string label) : recorder(std::move(label)) {}
    void add_f64(double x) {
        const auto u = double_bits(x);
        block[used++] = to_le((u & 0x7fffffffffffffffULL) > 0x7ff0000000000000ULL
                                  ? double_bits(canonical_nan_f64())
                                  : u);
        if (used == block.size())
            flush();
    }
    std::string finish(std::string_view description) {
        if (used)
            flush();
        return recorder.finish(description);
    }
};
} // namespace
std::vector<std::string> math_sweeps(bool nightly) {
    const unsigned n = nightly ? 10'000'000U : 1'000'000U;
    std::vector<std::string> lines;
    const auto key = derive_key(42, "math");
    auto run = [&](const char* name, auto body) {
        MathRecorder g(std::string("math.") + name);
        for (unsigned i = 0; i < n; ++i) {
            auto bits = rand_u64(key, i);
            const double u = u64_to_unit_f64(bits);
            const double x = 2 * u - 1;
            const double a = (i % 4 == 0) ? bits_double(bits) : 32 * x;
            body(g, x, u, a);
        }
        lines.push_back(g.finish(std::to_string(n) + " inputs, math key 42"));
    };
#define SAMPLE(name, expr)                                                                         \
    run(#name, [](MathRecorder& g, [[maybe_unused]] double x, [[maybe_unused]] double u,           \
                  [[maybe_unused]] double a) { g.add_f64(expr); })
    SAMPLE(sin, math::sin(a));
    SAMPLE(cos, math::cos(a));
    SAMPLE(tan, math::tan(a));
    SAMPLE(asin, math::asin(x));
    SAMPLE(acos, math::acos(x));
    SAMPLE(atan, math::atan(a));
    SAMPLE(atan2, math::atan2(a, 0.25 - x));
    SAMPLE(exp, math::exp(746 * x));
    SAMPLE(exp2, math::exp2(1076 * x));
    SAMPLE(log, math::log(math::abs(a)));
    SAMPLE(log2, math::log2(math::abs(a)));
    SAMPLE(pow, math::pow(2 * u, 32 * x));
    SAMPLE(cbrt, math::cbrt(a));
    SAMPLE(hypot, math::hypot(a, x));
    SAMPLE(sqrt, math::sqrt(math::abs(a)));
#undef SAMPLE
    run("exact", [](MathRecorder& g, double x, double, double a) {
        int e;
        g.add_f64(math::frexp(a, &e));
        g.add_f64(math::ldexp(x, e));
        g.add_f64(math::scalbn(x, e));
        g.add_f64(math::abs(a));
        g.add_f64(math::copysign(a, x));
        g.add_f64(math::floor(a));
        g.add_f64(math::ceil(a));
        g.add_f64(math::trunc(a));
    });
    run("helpers", [](MathRecorder& g, double x, double u, double a) {
        auto [s, c] = math::sincos(a);
        g.add_f64(s);
        g.add_f64(c);
        g.add_f64(math::min(a, x));
        g.add_f64(math::max(a, x));
        g.add_f64(math::clamp(a, -1., 1.));
        g.add_f64(math::lerp(x, 3., u));
        g.add_f64(math::smoothstep(u));
        g.add_f64(math::smootherstep(u));
        g.add_f64(math::fract(a));
        g.add_f64(math::wrap(10 * x, 3.));
        g.add_f64(math::deg_to_rad(x));
        g.add_f64(math::rad_to_deg(x));
    });
    run("dd", [](MathRecorder& g, double x, double u, double) {
        auto s = math::two_sum(x, 1.), p = math::two_prod(u, x);
        for (auto v : {s, p, math::dd_add(s, p), math::dd_mul(s, p)}) {
            g.add_f64(v.hi);
            g.add_f64(v.lo);
            g.add_f64(math::dd_to_double(v));
        }
    });
    Xoshiro256ss rng(42);
    run("normal", [&](MathRecorder& g, double, double, double) {
        auto [a, b] = normal_pair(rng);
        g.add_f64(a);
        g.add_f64(b);
    });
    return lines;
}
} // namespace terra::test
