#include "terra/core/bits.h"
#include "terra/core/error.h"
#include "terra/core/fp_env.h"
#include "terra/core/hash.h"
#include "terra/core/math/detmath.h"
#include "terra/core/rng.h"
#include "terra/noise/fractal.h"
#include "terra/noise/gradient.h"
#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

using namespace terra;

namespace {

constexpr double kEps = std::numeric_limits<double>::epsilon();
constexpr double kRangeSlack = 8.0 * kEps;

bool same_bits(const noise::Sample3& a, const noise::Sample3& b) {
    return double_bits(a.value) == double_bits(b.value) &&
           double_bits(a.grad.x) == double_bits(b.grad.x) &&
           double_bits(a.grad.y) == double_bits(b.grad.y) &&
           double_bits(a.grad.z) == double_bits(b.grad.z);
}

double component(math::Vec3d v, int axis) noexcept {
    return axis == 0 ? v.x : (axis == 1 ? v.y : v.z);
}

void check_close(double actual, double expected, double tolerance) {
    CHECK(math::abs(actual - expected) <= tolerance * (1.0 + math::abs(expected)));
}

void check_sample_range(const noise::Sample3& s, double bound_per_m) {
    REQUIRE(std::isfinite(s.value));
    REQUIRE(std::isfinite(s.grad.x));
    REQUIRE(std::isfinite(s.grad.y));
    REQUIRE(std::isfinite(s.grad.z));
    CHECK(s.value >= -1.0 - kRangeSlack);
    CHECK(s.value <= 1.0 + kRangeSlack);
    CHECK(math::length(s.grad) <= bound_per_m);
}

void expect_invalid_prepare(const noise::FractalParams& base_params, const noise::WarpParams& warp,
                            double min_wavelength_m, double max_abs_position_m, const char* label) {
    INFO(label);
    const auto result =
        noise::prepare_warp3(42, base_params, warp, min_wavelength_m, max_abs_position_m);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == ErrorCode::InvalidArgument);
    CHECK_FALSE(result.error().message.empty());
}

} // namespace

static_assert(std::is_trivially_copyable_v<noise::PreparedWarp3>);
static_assert(sizeof(noise::PreparedWarp3) < 8192);

TEST_CASE("noise/warp3/strength_zero", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.warp3.zero");
    constexpr noise::FractalParams base_params{256.0, 4, 0.5};
    constexpr noise::WarpParams warp_zero{{128.0, 3, 0.5}, 0.0};
    constexpr noise::WarpParams warp_neg_zero{{128.0, 3, 0.5}, -0.0};
    constexpr double max_position = 2048.0;
    constexpr std::array<math::Vec3d, 6> positions = {
        math::Vec3d{0.0, 0.0, 0.0},
        math::Vec3d{-0.0, 0.0, -0.0},
        math::Vec3d{1.0, -1.0, 1.0},
        math::Vec3d{123.25, -456.75, 789.5},
        math::Vec3d{-987.625, 321.125, -654.875},
        math::Vec3d{2048.0, -2048.0, 2048.0},
    };

    const auto base = noise::prepare3(key, base_params, 0.0, max_position);
    REQUIRE(base.has_value());
    const auto zero = noise::prepare_warp3(key, base_params, warp_zero, 0.0, max_position);
    const auto neg_zero = noise::prepare_warp3(key, base_params, warp_neg_zero, 0.0, max_position);
    REQUIRE(zero.has_value());
    REQUIRE(neg_zero.has_value());
    CHECK(double_bits(zero.value().warped_grad_bound_per_m()) ==
          double_bits(base.value().fbm_grad_bound_per_m()));
    CHECK(double_bits(neg_zero.value().warped_grad_bound_per_m()) ==
          double_bits(base.value().fbm_grad_bound_per_m()));

    for (const auto p : positions) {
        CAPTURE(p.x, p.y, p.z);
        const auto expected = base.value().fbm(p);
        const auto actual = zero.value().warped(p);
        const auto actual_neg = neg_zero.value().warped(p);
        CHECK(same_bits(actual, expected));
        CHECK(same_bits(actual_neg, expected));
        CHECK(same_bits(noise::warped3(key, base_params, warp_zero, p, 0.0), expected));
        CHECK(same_bits(noise::warped3(key, base_params, warp_neg_zero, p, 0.0), expected));
        check_sample_range(actual, zero.value().warped_grad_bound_per_m());
    }
}

TEST_CASE("noise/warp3/manual_chain", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.warp3.chain");
    constexpr noise::FractalParams base_params{256.0, 4, 0.6};
    constexpr noise::WarpParams warp{{128.0, 3, 0.5}, 37.5};
    constexpr double max_position = 4096.0;
    constexpr std::array<double, 3> cutoffs = {0.0, 64.0, 128.0};
    constexpr std::array<math::Vec3d, 6> positions = {
        math::Vec3d{12.5, -3.25, 7.75},
        math::Vec3d{-333.375, 256.625, -777.5},
        math::Vec3d{0.5, 0.5, 0.5},
        math::Vec3d{2048.25, -1024.5, 512.125},
        math::Vec3d{-1500.75, 1800.25, 900.5},
        math::Vec3d{0.0, -0.25, 1024.125},
    };

    double previous_bound = std::numeric_limits<double>::infinity();
    for (std::size_t ci = 0; ci < cutoffs.size(); ++ci) {
        const double cutoff = cutoffs[ci];
        const auto prepared = noise::prepare_warp3(key, base_params, warp, cutoff, max_position);
        REQUIRE(prepared.has_value());
        const auto base = noise::prepare3(key, base_params, cutoff, max_position + warp.strength_m);
        const auto w0 = noise::prepare3(derive_key(key, "warp", std::uint64_t{0}), warp.field,
                                        cutoff, max_position);
        const auto w1 = noise::prepare3(derive_key(key, "warp", std::uint64_t{1}), warp.field,
                                        cutoff, max_position);
        const auto w2 = noise::prepare3(derive_key(key, "warp", std::uint64_t{2}), warp.field,
                                        cutoff, max_position);
        REQUIRE(base.has_value());
        REQUIRE(w0.has_value());
        REQUIRE(w1.has_value());
        REQUIRE(w2.has_value());

        const double axis_bound = std::max(
            w0.value().fbm_grad_bound_per_m(),
            std::max(w1.value().fbm_grad_bound_per_m(), w2.value().fbm_grad_bound_per_m()));
        const double factor = 1.0 + math::abs(warp.strength_m) * math::sqrt(3.0) * axis_bound;
        const double expected_bound = base.value().fbm_grad_bound_per_m() * factor;
        check_close(prepared.value().warped_grad_bound_per_m(), expected_bound, 8.0 * kEps);
        CHECK(prepared.value().warped_grad_bound_per_m() <= previous_bound);
        previous_bound = prepared.value().warped_grad_bound_per_m();

        for (std::size_t pi = 0; pi < positions.size(); ++pi) {
            const math::Vec3d p = positions[pi];
            CAPTURE(ci, cutoff, pi, p.x, p.y, p.z);
            const noise::Sample3 s0 = w0.value().fbm(p);
            const noise::Sample3 s1 = w1.value().fbm(p);
            const noise::Sample3 s2 = w2.value().fbm(p);
            const math::Vec3d q{p.x + warp.strength_m * s0.value, p.y + warp.strength_m * s1.value,
                                p.z + warp.strength_m * s2.value};
            const noise::Sample3 base_sample = base.value().fbm(q);
            const math::Vec3d correction =
                (base_sample.grad.x * s0.grad + base_sample.grad.y * s1.grad) +
                base_sample.grad.z * s2.grad;
            noise::Sample3 expected;
            expected.value = base_sample.value;
            expected.grad.x = base_sample.grad.x + warp.strength_m * correction.x;
            expected.grad.y = base_sample.grad.y + warp.strength_m * correction.y;
            expected.grad.z = base_sample.grad.z + warp.strength_m * correction.z;

            const auto actual = prepared.value().warped(p);
            CHECK(same_bits(actual, expected));
            CHECK(same_bits(noise::warped3(key, base_params, warp, p, cutoff), expected));
            check_sample_range(actual, prepared.value().warped_grad_bound_per_m());
        }
    }
}

TEST_CASE("noise/warp3/derivative", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.warp3.derivative");
    constexpr noise::FractalParams base_params{512.0, 4, 0.5};
    constexpr std::array<double, 3> strengths = {0.0, 20.0, 200.0};
    constexpr double max_position = 4096.0;
    constexpr double shortest_base = 512.0 / 8.0;
    constexpr double h = 1e-5 * shortest_base;
    constexpr std::array<math::Vec3d, 4> positions = {
        math::Vec3d{123.25, -456.75, 789.5},
        math::Vec3d{-987.625, 321.125, -654.875},
        math::Vec3d{42.5, 900.75, -111.25},
        math::Vec3d{-333.375, -777.5, 256.625},
    };

    for (std::size_t si = 0; si < strengths.size(); ++si) {
        const noise::WarpParams warp{{1024.0, 3, 0.5}, strengths[si]};
        const auto prepared = noise::prepare_warp3(key, base_params, warp, 0.0, max_position);
        REQUIRE(prepared.has_value());
        for (std::size_t i = 0; i < positions.size(); ++i) {
            const math::Vec3d p = positions[i];
            CAPTURE(si, strengths[si], i, p.x, p.y, p.z);
            const auto center = prepared.value().warped(p);
            check_sample_range(center, prepared.value().warped_grad_bound_per_m());
            for (int axis = 0; axis < 3; ++axis) {
                math::Vec3d plus = p;
                math::Vec3d minus = p;
                plus[static_cast<std::size_t>(axis)] += h;
                minus[static_cast<std::size_t>(axis)] -= h;
                REQUIRE(component(plus, axis) != component(p, axis));
                REQUIRE(component(minus, axis) != component(p, axis));
                const double step = component(plus, axis) - component(minus, axis);
                const double fd =
                    (prepared.value().warped(plus).value - prepared.value().warped(minus).value) /
                    step;
                const double scaled_fd = fd * shortest_base;
                const double scaled_analytic = component(center.grad, axis) * shortest_base;
                const double tolerance = 3e-5 + 3e-4 * math::abs(scaled_analytic);
                CHECK(math::abs(scaled_fd - scaled_analytic) <= tolerance);
            }
        }
    }
}

TEST_CASE("noise/warp3/band_limit", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.warp3.band");
    constexpr noise::FractalParams base_params{256.0, 3, 0.5};
    constexpr noise::WarpParams warp{{64.0, 3, 0.5}, 30.0};
    constexpr double max_position = 4096.0;
    constexpr std::array<math::Vec3d, 4> positions = {
        math::Vec3d{123.25, -456.75, 789.5},
        math::Vec3d{-12.5, 3.25, -7.75},
        math::Vec3d{0.5, -0.5, 0.25},
        math::Vec3d{1024.125, 1024.875, -1024.375},
    };

    const auto all_warp_skipped = noise::prepare_warp3(key, base_params, warp, 64.0, max_position);
    const auto base = noise::prepare3(key, base_params, 64.0, max_position + warp.strength_m);
    REQUIRE(all_warp_skipped.has_value());
    REQUIRE(base.has_value());
    CHECK(double_bits(all_warp_skipped.value().warped_grad_bound_per_m()) ==
          double_bits(base.value().fbm_grad_bound_per_m()));
    for (const auto p : positions) {
        CAPTURE(p.x, p.y, p.z);
        const auto expected = base.value().fbm(p);
        const auto actual = all_warp_skipped.value().warped(p);
        CHECK(same_bits(actual, expected));
        check_sample_range(actual, all_warp_skipped.value().warped_grad_bound_per_m());
    }

    const auto all_base_skipped =
        noise::prepare_warp3(key, {64.0, 2, 0.5}, {{256.0, 2, 0.5}, 20.0}, 64.0, max_position);
    REQUIRE(all_base_skipped.has_value());
    for (const auto p : positions) {
        CAPTURE(p.x, p.y, p.z);
        const auto actual = all_base_skipped.value().warped(p);
        CHECK(actual.value == 0.0);
        CHECK(actual.grad.x == 0.0);
        CHECK(actual.grad.y == 0.0);
        CHECK(actual.grad.z == 0.0);
    }
}

TEST_CASE("noise/warp3/large_strength", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.warp3.large");
    constexpr noise::FractalParams base_params{1.0e6, 3, 0.5};
    constexpr noise::WarpParams warp{{1.0e12, 2, 0.5}, 1.0e12};
    constexpr double max_position = 2048.0;
    REQUIRE(noise::validate(warp).has_value());
    const auto prepared = noise::prepare_warp3(key, base_params, warp, 0.0, max_position);
    REQUIRE(prepared.has_value());
    CHECK(std::isfinite(prepared.value().warped_grad_bound_per_m()));
    CHECK(prepared.value().warped_grad_bound_per_m() > 0.0);

    constexpr std::array<math::Vec3d, 4> positions = {
        math::Vec3d{12.5, -3.25, 7.75},
        math::Vec3d{-500.25, 250.5, -125.125},
        math::Vec3d{0.5, -0.5, 0.25},
        math::Vec3d{1000.0, -1000.0, 1000.0},
    };
    for (const auto p : positions) {
        CAPTURE(p.x, p.y, p.z);
        const auto actual = prepared.value().warped(p);
        check_sample_range(actual, prepared.value().warped_grad_bound_per_m());
        CHECK(same_bits(noise::warped3(key, base_params, warp, p, 0.0), actual));
    }
}

TEST_CASE("noise/warp3/validation", "[unit]") {
    const FpEnvGuard guard;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    const double max_double = std::numeric_limits<double>::max();
    const double denorm_min = std::numeric_limits<double>::denorm_min();
    constexpr noise::FractalParams valid_base{1000.0, 4, 0.5};
    constexpr noise::FractalParams valid_field{1000.0, 4, 0.5};
    constexpr noise::WarpParams valid_warp{{1000.0, 4, 0.5}, 25.0};
    constexpr double limit = 0x1p50 - 2.0;

    REQUIRE(noise::validate(valid_base).has_value());
    REQUIRE(noise::validate(valid_warp).has_value());
    REQUIRE(noise::validate({{1000.0, 4, 0.5}, -0.0}).has_value());
    REQUIRE(noise::validate({{1000.0, 4, 0.5}, max_double}).has_value());
    REQUIRE(noise::prepare_warp3(42, valid_base, valid_warp, 0.0, 0.0).has_value());
    REQUIRE(noise::prepare_warp3(42, valid_base, {{1000.0, 4, 0.5}, -0.0}, 0.0, 0.0).has_value());

    const auto expect_bad_warp = [&](const noise::WarpParams& warp, const char* label) {
        INFO(label);
        const auto checked = noise::validate(warp);
        REQUIRE_FALSE(checked.has_value());
        CHECK(checked.error().code == ErrorCode::InvalidArgument);
        CHECK_FALSE(checked.error().message.empty());
        const auto prepared = noise::prepare_warp3(42, valid_base, warp, 0.0, 0.0);
        REQUIRE_FALSE(prepared.has_value());
        CHECK(prepared.error().code == ErrorCode::InvalidArgument);
        CHECK_FALSE(prepared.error().message.empty());
    };
    expect_bad_warp({{nan, 4, 0.5}, 25.0}, "warp field wavelength NaN");
    expect_bad_warp({{inf, 4, 0.5}, 25.0}, "warp field wavelength +inf");
    expect_bad_warp({{0.0, 4, 0.5}, 25.0}, "warp field wavelength zero");
    expect_bad_warp({{-1.0, 4, 0.5}, 25.0}, "warp field wavelength negative");
    expect_bad_warp({{1000.0, 0, 0.5}, 25.0}, "warp field zero octaves");
    expect_bad_warp({{1000.0, 25, 0.5}, 25.0}, "warp field too many octaves");
    expect_bad_warp({{1000.0, 4, 0.0}, 25.0}, "warp field gain zero");
    expect_bad_warp({{1000.0, 4, 2.0}, 25.0}, "warp field gain above one");
    expect_bad_warp({{denorm_min, 1, 0.5}, 25.0}, "warp field reciprocal overflow");
    expect_bad_warp({{valid_field}, nan}, "warp strength NaN");
    expect_bad_warp({{valid_field}, inf}, "warp strength +inf");
    expect_bad_warp({{valid_field}, -inf}, "warp strength -inf");
    expect_bad_warp({{valid_field}, -1.0}, "warp strength negative");
    expect_bad_warp({{valid_field}, -denorm_min}, "warp strength negative subnormal");

    expect_invalid_prepare({nan, 4, 0.5}, valid_warp, 0.0, 0.0, "base wavelength NaN");
    expect_invalid_prepare({1000.0, 0, 0.5}, valid_warp, 0.0, 0.0, "base zero octaves");
    expect_invalid_prepare({1000.0, 4, 2.0}, valid_warp, 0.0, 0.0, "base gain above one");
    expect_invalid_prepare(valid_base, valid_warp, nan, 0.0, "cutoff NaN");
    expect_invalid_prepare(valid_base, valid_warp, inf, 0.0, "cutoff +inf");
    expect_invalid_prepare(valid_base, valid_warp, -1.0, 0.0, "cutoff negative");
    expect_invalid_prepare(valid_base, valid_warp, 0.0, nan, "max position NaN");
    expect_invalid_prepare(valid_base, valid_warp, 0.0, inf, "max position +inf");
    expect_invalid_prepare(valid_base, valid_warp, 0.0, -1.0, "max position negative");

    constexpr noise::FractalParams base_one{1.0, 1, 1.0};
    constexpr noise::FractalParams long_wave{0x1p60, 1, 1.0};
    REQUIRE(noise::prepare_warp3(42, base_one, {{0x1p60, 1, 1.0}, 0.0}, 0.0, limit).has_value());
    REQUIRE(noise::prepare_warp3(42, base_one, {{0x1p60, 1, 1.0}, 100.0}, 0.0, limit - 100.0)
                .has_value());
    expect_invalid_prepare(base_one, {{0x1p60, 1, 1.0}, 0.5}, 0.0, limit,
                           "warped base bound above limit");
    expect_invalid_prepare(base_one, {{0x1p60, 1, 1.0}, 100.0}, 0.0, limit - 99.75,
                           "warped base bound above limit by one step");
    expect_invalid_prepare(long_wave, {{1.0, 1, 1.0}, 0.0}, 0.0, 0x1p50 - 1.0,
                           "warp field ratio above limit");
    expect_invalid_prepare(long_wave, {{0.5, 1, 1.0}, 0.0}, 0.0, limit,
                           "warp field ratio above limit at bound");
    expect_invalid_prepare(base_one, {{0x1p60, 1, 1.0}, 0.5}, 0.0, limit, "base ratio above limit");
    expect_invalid_prepare(base_one, {{0x1p60, 1, 1.0}, 1.0}, 1.0, limit,
                           "overlapping bounds still checked");

    expect_invalid_prepare(valid_base, {{1000.0, 4, 0.5}, 0x1p1023}, 0.0, 0x1p1023,
                           "base position bound overflow");
    expect_invalid_prepare({max_double, 1, 1.0}, {{64.0, 1, 1.0}, max_double}, 64.0, 0.0,
                           "scaled strength overflow");
    expect_invalid_prepare({max_double, 1, 1.0}, {{1e-300, 1, 1.0}, 1e308}, 0.0, 0.0,
                           "warp Jacobian product overflow");
    expect_invalid_prepare({0x1p-1020, 1, 1.0}, valid_warp, 1e300, 0.0,
                           "base parameter validation independent of cutoff");
}
