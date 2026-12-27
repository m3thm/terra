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
#include <iomanip>
#include <limits>
#include <type_traits>
#include <vector>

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

double weight_for(double lambda, double min_wavelength_m) noexcept {
    if (!(min_wavelength_m > 0.0))
        return 1.0;
    return math::clamp(lambda / min_wavelength_m - 1.0, 0.0, 1.0);
}

math::Vec3d octave_offset(std::uint64_t octave_key) noexcept {
    return {u64_to_unit_f64(rand_u64(octave_key, 0)), u64_to_unit_f64(rand_u64(octave_key, 1)),
            u64_to_unit_f64(rand_u64(octave_key, 2))};
}

double total_amplitude(const noise::FractalParams& params) noexcept {
    double total = 0.0;
    double amplitude = 1.0;
    for (int o = 0; o < params.octaves; ++o) {
        total += amplitude;
        amplitude *= params.gain;
    }
    return total;
}

struct ExpectedFields {
    noise::Sample3 fbm;
    noise::Sample3 ridged;
};

ExpectedFields expected_fields(std::uint64_t key, const noise::FractalParams& params,
                               double min_wavelength_m, math::Vec3d pos_m) noexcept {
    const double total = total_amplitude(params);
    double fbm_value = 0.0;
    math::Vec3d fbm_grad{};
    double ridged_value = 0.0;
    math::Vec3d ridged_grad{};
    double amplitude = 1.0;
    double wavelength = params.wavelength_m;
    for (int o = 0; o < params.octaves; ++o) {
        const double weight = weight_for(wavelength, min_wavelength_m);
        if (weight == 0.0) {
            ridged_value += amplitude * noise::kRidgedMean3;
        } else {
            const auto octave_key = derive_key(key, "octave", static_cast<std::uint64_t>(o));
            const auto offset = octave_offset(octave_key);
            const math::Vec3d q = pos_m / wavelength + offset;
            const auto n = noise::gradient3(octave_key, q);

            const double c = amplitude * weight;
            fbm_value += c * n.value;
            fbm_grad = fbm_grad + (c / wavelength) * n.grad;

            const double qv = 1.0 - math::abs(n.value);
            const double sign = n.value > 0.0 ? 1.0 : (n.value < 0.0 ? -1.0 : 0.0);
            ridged_value += amplitude * (weight * (qv * qv) + (1.0 - weight) * noise::kRidgedMean3);
            ridged_grad =
                ridged_grad + (amplitude * weight * (-2.0 * qv * sign) / wavelength) * n.grad;
        }
        if (o + 1 < params.octaves) {
            amplitude *= params.gain;
            wavelength *= 0.5;
        }
    }
    fbm_value /= total;
    fbm_grad.x /= total;
    fbm_grad.y /= total;
    fbm_grad.z /= total;
    ridged_value /= total;
    ridged_grad.x /= total;
    ridged_grad.y /= total;
    ridged_grad.z /= total;
    return {{fbm_value, fbm_grad}, {ridged_value, ridged_grad}};
}

double shortest_evaluated_wavelength(const noise::FractalParams& params,
                                     double min_wavelength_m) noexcept {
    double lambda = params.wavelength_m;
    double shortest = 0.0;
    for (int o = 0; o < params.octaves; ++o) {
        if (weight_for(lambda, min_wavelength_m) > 0.0)
            shortest = lambda;
        if (o + 1 < params.octaves)
            lambda *= 0.5;
    }
    return shortest;
}

bool ridged_smooth_at(std::uint64_t key, const noise::FractalParams& params,
                      double min_wavelength_m, math::Vec3d pos_m) noexcept {
    double lambda = params.wavelength_m;
    for (int o = 0; o < params.octaves; ++o) {
        const double weight = weight_for(lambda, min_wavelength_m);
        if (weight > 0.0) {
            const auto octave_key = derive_key(key, "octave", static_cast<std::uint64_t>(o));
            const auto offset = octave_offset(octave_key);
            const math::Vec3d q = pos_m / lambda + offset;
            const auto n = noise::gradient3(octave_key, q);
            if (math::abs(n.value) < 0.05)
                return false;
        }
        if (o + 1 < params.octaves)
            lambda *= 0.5;
    }
    return true;
}

void check_sample_range(const noise::Sample3& s, bool ridged, double bound_per_m) {
    REQUIRE(std::isfinite(s.value));
    REQUIRE(std::isfinite(s.grad.x));
    REQUIRE(std::isfinite(s.grad.y));
    REQUIRE(std::isfinite(s.grad.z));
    if (ridged) {
        CHECK(s.value >= -kRangeSlack);
        CHECK(s.value <= 1.0 + kRangeSlack);
    } else {
        CHECK(s.value >= -1.0 - kRangeSlack);
        CHECK(s.value <= 1.0 + kRangeSlack);
    }
    CHECK(math::length(s.grad) <= bound_per_m);
}

void check_close(double actual, double expected, double tolerance) {
    CHECK(math::abs(actual - expected) <= tolerance * (1.0 + math::abs(expected)));
}

void expect_invalid_prepare(const noise::FractalParams& params, double min_wavelength_m,
                            double max_abs_position_m, const char* label) {
    INFO(label);
    const auto result = noise::prepare3(42, params, min_wavelength_m, max_abs_position_m);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == ErrorCode::InvalidArgument);
    CHECK_FALSE(result.error().message.empty());
}

} // namespace

static_assert(std::is_trivially_copyable_v<noise::PreparedFractal3>);
static_assert(sizeof(noise::PreparedFractal3) < 2048);

TEST_CASE("noise/fractal3/reference", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.noise");
    static_assert(derive_key(42, "test.noise") == 0x40ce27ac9542856bULL);
    constexpr noise::FractalParams params{2000000.0, 6, 0.5};
    constexpr math::Vec3d pos{3822600.0, -4077440.0, 3058080.0};
    constexpr double max_position = 0x1p22;

    const auto full = noise::prepare3(key, params, 0.0, max_position);
    REQUIRE(full.has_value());
    const auto fbm = full.value().fbm(pos);
    const auto ridged = full.value().ridged(pos);
    CHECK(double_bits(fbm.value) == double_bits(-0x1.7f6974f086ddfp-3));
    CHECK(double_bits(fbm.grad.x) == double_bits(-1.7836994513139465e-07));
    CHECK(double_bits(fbm.grad.y) == double_bits(-2.695289677942518e-07));
    CHECK(double_bits(fbm.grad.z) == double_bits(9.1884593089306401e-08));
    CHECK(double_bits(ridged.value) == double_bits(0x1.53f8970ffeb05p-1));
    check_sample_range(fbm, false, full.value().fbm_grad_bound_per_m());
    check_sample_range(ridged, true, full.value().ridged_grad_bound_per_m());

    const auto limited = noise::prepare3(key, params, 100000.0, max_position);
    REQUIRE(limited.has_value());
    const auto limited_fbm = limited.value().fbm(pos);
    const auto limited_ridged = limited.value().ridged(pos);
    CHECK(double_bits(limited_fbm.value) == double_bits(-0x1.71c9e379b69dbp-3));
    CHECK(double_bits(limited_ridged.value) == double_bits(0x1.529846ef86bd6p-1));
    check_sample_range(limited_fbm, false, limited.value().fbm_grad_bound_per_m());
    check_sample_range(limited_ridged, true, limited.value().ridged_grad_bound_per_m());

    CHECK(same_bits(fbm, noise::fbm3(key, params, pos, 0.0)));
    CHECK(same_bits(ridged, noise::ridged3(key, params, pos, 0.0)));
    CHECK(same_bits(limited_fbm, noise::fbm3(key, params, pos, 100000.0)));
    CHECK(same_bits(limited_ridged, noise::ridged3(key, params, pos, 100000.0)));
}

TEST_CASE("noise/fractal3/one_octave", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.fractal3.one");
    constexpr noise::FractalParams params{256.0, 1, 0.25};
    constexpr math::Vec3d pos{123.25, -77.5, 44.125};
    const auto prepared = noise::prepare3(key, params, 0.0, 1024.0);
    REQUIRE(prepared.has_value());

    const auto octave_key = derive_key(key, "octave", std::uint64_t{0});
    const auto offset = octave_offset(octave_key);
    const math::Vec3d q = pos / params.wavelength_m + offset;
    const auto n = noise::gradient3(octave_key, q);

    const double fbm_scale = 1.0 / params.wavelength_m;
    const noise::Sample3 expected_fbm{n.value, n.grad * fbm_scale};
    CHECK(same_bits(prepared.value().fbm(pos), expected_fbm));

    const double qv = 1.0 - math::abs(n.value);
    const double sign = n.value > 0.0 ? 1.0 : (n.value < 0.0 ? -1.0 : 0.0);
    const double ridged_scale = (-2.0 * qv * sign) / params.wavelength_m;
    const noise::Sample3 expected_ridged{qv * qv, n.grad * ridged_scale};
    CHECK(same_bits(prepared.value().ridged(pos), expected_ridged));

    check_sample_range(prepared.value().fbm(pos), false, prepared.value().fbm_grad_bound_per_m());
    check_sample_range(prepared.value().ridged(pos), true,
                       prepared.value().ridged_grad_bound_per_m());
}

TEST_CASE("noise/fractal3/band_limit", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.fractal3.band");
    constexpr noise::FractalParams params{1024.0, 3, 0.5};
    constexpr math::Vec3d pos{321.5, -654.25, 987.125};
    constexpr double max_position = 2048.0;

    CHECK(weight_for(1024.0, 1024.0) == 0.0);
    CHECK(weight_for(1024.0, 512.0) == 1.0);
    CHECK(weight_for(1024.0, 256.0) == 1.0);
    CHECK(weight_for(512.0, 512.0) == 0.0);
    CHECK(weight_for(1024.0, 0.0) == 1.0);

    const auto full = noise::prepare3(key, params, 0.0, max_position);
    const auto all_one = noise::prepare3(key, params, 128.0, max_position);
    REQUIRE(full.has_value());
    REQUIRE(all_one.has_value());
    CHECK(same_bits(full.value().fbm(pos), all_one.value().fbm(pos)));
    CHECK(same_bits(full.value().ridged(pos), all_one.value().ridged(pos)));

    constexpr std::array<double, 10> cutoffs = {0.0,
                                                128.0,
                                                256.0,
                                                512.0,
                                                768.0,
                                                512.0 - 0x1p-43,
                                                512.0 + 0x1p-43,
                                                1024.0,
                                                1024.0 - 0x1p-42,
                                                1024.0 + 0x1p-42};
    for (std::size_t i = 0; i < cutoffs.size(); ++i) {
        const double cutoff = cutoffs[i];
        CAPTURE(cutoff);
        const auto prepared = noise::prepare3(key, params, cutoff, max_position);
        REQUIRE(prepared.has_value());
        const auto fbm = prepared.value().fbm(pos);
        const auto ridged = prepared.value().ridged(pos);
        const auto expected = expected_fields(key, params, cutoff, pos);
        check_close(fbm.value, expected.fbm.value, 1024.0 * kEps);
        check_close(fbm.grad.x, expected.fbm.grad.x, 1024.0 * kEps);
        check_close(fbm.grad.y, expected.fbm.grad.y, 1024.0 * kEps);
        check_close(fbm.grad.z, expected.fbm.grad.z, 1024.0 * kEps);
        check_close(ridged.value, expected.ridged.value, 1024.0 * kEps);
        check_close(ridged.grad.x, expected.ridged.grad.x, 1024.0 * kEps);
        check_close(ridged.grad.y, expected.ridged.grad.y, 1024.0 * kEps);
        check_close(ridged.grad.z, expected.ridged.grad.z, 1024.0 * kEps);
    }

    const auto all_skipped = noise::prepare3(key, params, 1024.0, max_position);
    REQUIRE(all_skipped.has_value());
    const auto skipped_fbm = all_skipped.value().fbm(pos);
    const auto skipped_ridged = all_skipped.value().ridged(pos);
    CHECK(skipped_fbm.value == 0.0);
    CHECK(skipped_fbm.grad.x == 0.0);
    CHECK(skipped_fbm.grad.y == 0.0);
    CHECK(skipped_fbm.grad.z == 0.0);
    CHECK(all_skipped.value().fbm_grad_bound_per_m() == 0.0);
    CHECK(all_skipped.value().ridged_grad_bound_per_m() == 0.0);
    CHECK(math::abs(skipped_ridged.value - noise::kRidgedMean3) <= 64.0 * kEps);
    CHECK(skipped_ridged.grad.x == 0.0);
    CHECK(skipped_ridged.grad.y == 0.0);
    CHECK(skipped_ridged.grad.z == 0.0);
}

TEST_CASE("noise/fractal3/ridged_cusp", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.fractal3.cusp");
    constexpr noise::FractalParams params{4.0, 1, 1.0};
    constexpr double max_position = 4.0;
    const auto octave_key = derive_key(key, "octave", std::uint64_t{0});
    const auto offset = octave_offset(octave_key);
    const math::Vec3d pos{(1.0 - offset.x) * params.wavelength_m,
                          (1.0 - offset.y) * params.wavelength_m,
                          (1.0 - offset.z) * params.wavelength_m};
    const math::Vec3d q = pos / params.wavelength_m + offset;
    REQUIRE(q.x == 1.0);
    REQUIRE(q.y == 1.0);
    REQUIRE(q.z == 1.0);
    const auto n = noise::gradient3(octave_key, q);
    REQUIRE(n.value == 0.0);

    const auto prepared = noise::prepare3(key, params, 0.0, max_position);
    REQUIRE(prepared.has_value());
    const auto ridged = prepared.value().ridged(pos);
    CHECK(ridged.value == 1.0);
    CHECK(ridged.grad.x == 0.0);
    CHECK(ridged.grad.y == 0.0);
    CHECK(ridged.grad.z == 0.0);

    const double delta = 1e-4 * params.wavelength_m;
    math::Vec3d minus_pos = pos;
    math::Vec3d plus_pos = pos;
    minus_pos.x -= delta;
    plus_pos.x += delta;
    const auto minus = prepared.value().ridged(minus_pos);
    const auto plus = prepared.value().ridged(plus_pos);
    CHECK(minus.value >= 0.0);
    CHECK(minus.value <= 1.0);
    CHECK(plus.value >= 0.0);
    CHECK(plus.value <= 1.0);
    CHECK(math::abs(minus.value - plus.value) < 1e-3);
    CHECK(math::length(minus.grad) <= prepared.value().ridged_grad_bound_per_m());
    CHECK(math::length(plus.grad) <= prepared.value().ridged_grad_bound_per_m());
}

TEST_CASE("noise/fractal3/ridged_mean", "[unit]") {
    const FpEnvGuard guard;
    constexpr noise::FractalParams params{1000.0, 5, 0.5};
    constexpr double max_position = 1000000.0;
    constexpr std::array<double, 4> cutoffs = {0.0, 250.0, 500.0, 1000.0};
    constexpr int kSamplesPerKey = 2048;
    constexpr int kKeys = 4;
    std::array<double, cutoffs.size()> means{};
    for (std::size_t c = 0; c < cutoffs.size(); ++c) {
        double sum = 0.0;
        for (int k = 0; k < kKeys; ++k) {
            const auto key = derive_key(42, "test.fractal3.mean", static_cast<std::uint64_t>(k));
            const auto prepared = noise::prepare3(key, params, cutoffs[c], max_position);
            REQUIRE(prepared.has_value());
            Xoshiro256ss rng(std::uint64_t{0x6d65616e33643300} + static_cast<std::uint64_t>(k));
            for (int i = 0; i < kSamplesPerKey; ++i) {
                const double x = (2.0 * uniform_f64(rng) - 1.0) * max_position;
                const double y = (2.0 * uniform_f64(rng) - 1.0) * max_position;
                const double z = (2.0 * uniform_f64(rng) - 1.0) * max_position;
                const auto s = prepared.value().ridged({x, y, z});
                REQUIRE(std::isfinite(s.value));
                REQUIRE(std::isfinite(s.grad.x));
                REQUIRE(std::isfinite(s.grad.y));
                REQUIRE(std::isfinite(s.grad.z));
                CHECK(s.value >= -kRangeSlack);
                CHECK(s.value <= 1.0 + kRangeSlack);
                sum += s.value;
            }
        }
        means[c] = sum / static_cast<double>(kSamplesPerKey * kKeys);
        INFO("cutoff " << cutoffs[c] << ", mean " << std::setprecision(17) << means[c]);
        CHECK(math::abs(means[c] - noise::kRidgedMean3) <= 0.01);
    }
    const auto [min_it, max_it] = std::minmax_element(means.begin(), means.end());
    CHECK(*max_it - *min_it <= 0.01);
}

TEST_CASE("noise/fractal3/derivative", "[unit]") {
    const FpEnvGuard guard;
    constexpr noise::FractalParams params{1024.0, 5, 0.5};
    constexpr double max_position = 2048.0;
    constexpr std::array<math::Vec3d, 4> fbm_positions = {
        math::Vec3d{123.25, -456.75, 789.5}, math::Vec3d{-987.625, 321.125, -654.875},
        math::Vec3d{42.5, 900.75, -111.25}, math::Vec3d{-333.375, -777.5, 256.625}};
    constexpr std::array<double, 3> cutoffs = {0.0, 256.0, 384.0};
    for (std::size_t ci = 0; ci < cutoffs.size(); ++ci) {
        const double cutoff = cutoffs[ci];
        const auto key = derive_key(42, "test.fractal3.derivative", static_cast<std::uint64_t>(ci));
        const auto prepared = noise::prepare3(key, params, cutoff, max_position);
        REQUIRE(prepared.has_value());
        const double shortest = shortest_evaluated_wavelength(params, cutoff);
        REQUIRE(shortest > 0.0);
        const double h = 1e-5 * shortest;
        const double tolerance_abs = 1e-6;

        for (std::size_t i = 0; i < fbm_positions.size(); ++i) {
            const math::Vec3d p = fbm_positions[i];
            CAPTURE(ci, cutoff, shortest, h, i, p.x, p.y, p.z);
            const auto center = prepared.value().fbm(p);
            check_sample_range(center, false, prepared.value().fbm_grad_bound_per_m());
            for (int axis = 0; axis < 3; ++axis) {
                math::Vec3d plus{p.x, p.y, p.z};
                math::Vec3d minus{p.x, p.y, p.z};
                plus[static_cast<std::size_t>(axis)] += h;
                minus[static_cast<std::size_t>(axis)] -= h;
                REQUIRE(component(plus, axis) != component(p, axis));
                REQUIRE(component(minus, axis) != component(p, axis));
                const double step = component(plus, axis) - component(minus, axis);
                const double fd =
                    (prepared.value().fbm(plus).value - prepared.value().fbm(minus).value) / step;
                const double scaled_fd = fd * shortest;
                const double scaled_analytic = component(center.grad, axis) * shortest;
                const double tolerance = tolerance_abs + 1e-4 * math::abs(scaled_analytic);
                CHECK(math::abs(scaled_fd - scaled_analytic) <= tolerance);
            }
        }

        std::vector<math::Vec3d> ridged_positions;
        Xoshiro256ss rng(std::uint64_t{0x7269646765643300} + static_cast<std::uint64_t>(ci));
        while (ridged_positions.size() < 4) {
            const double x = (2.0 * uniform_f64(rng) - 1.0) * 500.0;
            const double y = (2.0 * uniform_f64(rng) - 1.0) * 500.0;
            const double z = (2.0 * uniform_f64(rng) - 1.0) * 500.0;
            const math::Vec3d p{x, y, z};
            if (ridged_smooth_at(key, params, cutoff, p))
                ridged_positions.push_back(p);
        }
        for (std::size_t i = 0; i < ridged_positions.size(); ++i) {
            const math::Vec3d p = ridged_positions[i];
            CAPTURE(ci, cutoff, shortest, h, i, p.x, p.y, p.z);
            const auto center = prepared.value().ridged(p);
            check_sample_range(center, true, prepared.value().ridged_grad_bound_per_m());
            for (int axis = 0; axis < 3; ++axis) {
                math::Vec3d plus{p.x, p.y, p.z};
                math::Vec3d minus{p.x, p.y, p.z};
                plus[static_cast<std::size_t>(axis)] += h;
                minus[static_cast<std::size_t>(axis)] -= h;
                REQUIRE(component(plus, axis) != component(p, axis));
                REQUIRE(component(minus, axis) != component(p, axis));
                const double step = component(plus, axis) - component(minus, axis);
                const double fd =
                    (prepared.value().ridged(plus).value - prepared.value().ridged(minus).value) /
                    step;
                const double scaled_fd = fd * shortest;
                const double scaled_analytic = component(center.grad, axis) * shortest;
                const double tolerance = 2e-6 + 2e-4 * math::abs(scaled_analytic);
                CHECK(math::abs(scaled_fd - scaled_analytic) <= tolerance);
            }
        }
    }
}

TEST_CASE("noise/fractal3/bounds", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.fractal3.bounds");
    constexpr noise::FractalParams params{1000.0, 5, 0.5};
    constexpr double max_position = 8192.0;
    constexpr std::array<double, 5> cutoffs = {0.0, 100.0, 250.0, 500.0, 1000.0};
    constexpr std::array<math::Vec3d, 4> positions = {
        math::Vec3d{127.5, -342.25, 512.125}, math::Vec3d{-2048.0, 1000.25, -15.75},
        math::Vec3d{0.0, 0.0, 0.0}, math::Vec3d{4096.5, -4095.875, 2048.25}};
    const double total = total_amplitude(params);
    double previous_fbm_bound = std::numeric_limits<double>::infinity();
    for (std::size_t ci = 0; ci < cutoffs.size(); ++ci) {
        const double cutoff = cutoffs[ci];
        const auto prepared = noise::prepare3(key, params, cutoff, max_position);
        REQUIRE(prepared.has_value());
        double lambda = params.wavelength_m;
        double amplitude = 1.0;
        double accumulated = 0.0;
        for (int o = 0; o < params.octaves; ++o) {
            const double weight = weight_for(lambda, cutoff);
            accumulated += amplitude * weight * noise::kMaxGrad3 / lambda;
            if (o + 1 < params.octaves) {
                lambda *= 0.5;
                amplitude *= params.gain;
            }
        }
        const double expected_fbm = accumulated / total;
        const double expected_ridged = 4.0 * expected_fbm;
        CHECK(prepared.value().fbm_grad_bound_per_m() <= previous_fbm_bound);
        previous_fbm_bound = prepared.value().fbm_grad_bound_per_m();
        check_close(prepared.value().fbm_grad_bound_per_m(), expected_fbm, 64.0 * kEps);
        check_close(prepared.value().ridged_grad_bound_per_m(), expected_ridged, 64.0 * kEps);
        for (const auto& pos : positions) {
            const auto fbm = prepared.value().fbm(pos);
            const auto ridged = prepared.value().ridged(pos);
            check_sample_range(fbm, false, prepared.value().fbm_grad_bound_per_m());
            check_sample_range(ridged, true, prepared.value().ridged_grad_bound_per_m());
        }
    }
    const auto skipped = noise::prepare3(key, params, 1000.0, max_position);
    REQUIRE(skipped.has_value());
    CHECK(skipped.value().fbm_grad_bound_per_m() == 0.0);
    CHECK(skipped.value().ridged_grad_bound_per_m() == 0.0);
}

TEST_CASE("noise/fractal3/validation", "[unit]") {
    const FpEnvGuard guard;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    const double denorm_min = std::numeric_limits<double>::denorm_min();
    const double max_double = std::numeric_limits<double>::max();
    constexpr noise::FractalParams valid{1000.0, 4, 0.5};

    REQUIRE(noise::validate(valid).has_value());
    const auto base = noise::prepare3(42, valid, 0.0, 1000.0);
    REQUIRE(base.has_value());

    const auto expect_bad_params = [&](const noise::FractalParams& params, const char* label) {
        INFO(label);
        const auto checked = noise::validate(params);
        REQUIRE_FALSE(checked.has_value());
        CHECK(checked.error().code == ErrorCode::InvalidArgument);
        CHECK_FALSE(checked.error().message.empty());
        const auto prepared = noise::prepare3(42, params, 0.0, 0.0);
        REQUIRE_FALSE(prepared.has_value());
        CHECK(prepared.error().code == ErrorCode::InvalidArgument);
        CHECK_FALSE(prepared.error().message.empty());
    };
    expect_bad_params({nan, 4, 0.5}, "wavelength NaN");
    expect_bad_params({inf, 4, 0.5}, "wavelength +inf");
    expect_bad_params({-inf, 4, 0.5}, "wavelength -inf");
    expect_bad_params({0.0, 4, 0.5}, "wavelength zero");
    expect_bad_params({-0.0, 4, 0.5}, "wavelength negative zero");
    expect_bad_params({-1.0, 4, 0.5}, "wavelength negative");
    expect_bad_params({1000.0, 0, 0.5}, "zero octaves");
    expect_bad_params({1000.0, -1, 0.5}, "negative octaves");
    expect_bad_params({1000.0, 25, 0.5}, "too many octaves");
    expect_bad_params({1000.0, 4, nan}, "gain NaN");
    expect_bad_params({1000.0, 4, inf}, "gain +inf");
    expect_bad_params({1000.0, 4, -inf}, "gain -inf");
    expect_bad_params({1000.0, 4, 0.0}, "gain zero");
    expect_bad_params({1000.0, 4, -0.0}, "gain negative zero");
    expect_bad_params({1000.0, 4, -0.25}, "gain negative");
    expect_bad_params({1000.0, 4, 1.0 + kEps}, "gain above one");
    expect_bad_params({1000.0, 4, 2.0}, "gain two");
    expect_bad_params({denorm_min, 1, 0.5}, "wavelength reciprocal overflow");
    expect_bad_params({denorm_min, 2, 0.5}, "wavelength underflow");
    expect_bad_params({0x1p-1024, 1, 0.5}, "subnormal reciprocal overflow");
    expect_bad_params({0x1p-1020, 1, 0.5}, "gradient bound overflow");
    expect_bad_params({0x1p-1018, 1, 0.5}, "ridged bound overflow");

    const auto expect_valid_params = [&](const noise::FractalParams& params,
                                         double min_wavelength_m, double max_position,
                                         const char* label) {
        INFO(label);
        REQUIRE(noise::validate(params).has_value());
        const auto prepared = noise::prepare3(42, params, min_wavelength_m, max_position);
        REQUIRE(prepared.has_value());
        return prepared.value();
    };
    (void)expect_valid_params(valid, 0.0, 0.0, "base");
    (void)expect_valid_params({1000.0, 24, 1.0}, 0.0, 0.0, "max octaves gain one");
    (void)expect_valid_params({1000.0, 24, denorm_min}, 0.0, 0.0,
                              "underflowing amplitudes allowed");
    (void)expect_valid_params({max_double, 24, 1.0}, 0.0, 0.0, "large wavelength");
    (void)expect_valid_params({0x1p-1017, 1, 1.0}, 0.0, 0.0, "small wavelength bound edge");
    (void)expect_valid_params(valid, -0.0, -0.0, "negative zero cutoff and bound");
    (void)expect_valid_params(valid, max_double, 0.0, "max cutoff");
    (void)expect_valid_params(valid, 0.0, 1000.0, "positive position bound");
    const auto extreme =
        expect_valid_params({0x1p-1000, 1, 1.0}, 0.0, 0.0, "small wavelength finite evaluation");
    const auto extreme_sample = extreme.fbm({0.0, 0.0, 0.0});
    REQUIRE(std::isfinite(extreme_sample.value));
    REQUIRE(std::isfinite(extreme_sample.grad.x));
    REQUIRE(std::isfinite(extreme_sample.grad.y));
    REQUIRE(std::isfinite(extreme_sample.grad.z));

    expect_invalid_prepare(valid, nan, 0.0, "cutoff NaN");
    expect_invalid_prepare(valid, inf, 0.0, "cutoff +inf");
    expect_invalid_prepare(valid, -inf, 0.0, "cutoff -inf");
    expect_invalid_prepare(valid, -1.0, 0.0, "cutoff negative");
    expect_invalid_prepare(valid, 0.0, nan, "max position NaN");
    expect_invalid_prepare(valid, 0.0, inf, "max position +inf");
    expect_invalid_prepare(valid, 0.0, -inf, "max position -inf");
    expect_invalid_prepare(valid, 0.0, -1.0, "max position negative");

    constexpr double limit = 0x1p50 - 2.0;
    REQUIRE(noise::prepare3(42, {1.0, 1, 1.0}, 0.0, limit).has_value());
    expect_invalid_prepare({1.0, 1, 1.0}, 0.0, 0x1p50 - 1.75, "bound just above limit");
    expect_invalid_prepare({1.0, 1, 1.0}, 0.0, 0x1p50, "bound at coordinate limit");
    constexpr double b5 = limit * 64.0;
    REQUIRE(noise::prepare3(42, {1024.0, 5, 0.5}, 0.0, b5).has_value());
    expect_invalid_prepare({1024.0, 5, 0.5}, 0.0, b5 + 8.0, "scaled bound above limit");
    expect_invalid_prepare({1024.0, 5, 0.5}, 1024.0, b5 + 8.0, "band-limited bound still checked");
    expect_invalid_prepare({0x1p-1018, 1, 0.5}, 1e300, 0.0,
                           "overflowing bound independent of cutoff");
}
