#include "terra/core/bits.h"
#include "terra/core/fp_env.h"
#include "terra/core/hash.h"
#include "terra/core/math/detmath.h"
#include "terra/core/rng.h"
#include "terra/noise/gradient.h"
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>

using namespace terra;

namespace {

constexpr double kRangeSlack = 8.0 * std::numeric_limits<double>::epsilon();

bool same_bits(const noise::Sample3& a, const noise::Sample3& b) {
    return double_bits(a.value) == double_bits(b.value) &&
           double_bits(a.grad.x) == double_bits(b.grad.x) &&
           double_bits(a.grad.y) == double_bits(b.grad.y) &&
           double_bits(a.grad.z) == double_bits(b.grad.z);
}

void check_sample_bounds(const noise::Sample3& s) {
    REQUIRE(std::isfinite(s.value));
    REQUIRE(std::isfinite(s.grad.x));
    REQUIRE(std::isfinite(s.grad.y));
    REQUIRE(std::isfinite(s.grad.z));
    CHECK(s.value >= -1.0 - kRangeSlack);
    CHECK(s.value <= 1.0 + kRangeSlack);
    CHECK(math::length(s.grad) <= noise::kMaxGrad3);
}

double ulp_at(double v) noexcept {
    int exponent = 0;
    (void)math::frexp(math::abs(v), &exponent);
    return math::ldexp(1.0, exponent - 53);
}

double component(math::Vec3d v, int axis) noexcept {
    return axis == 0 ? v.x : (axis == 1 ? v.y : v.z);
}

math::Vec3d axis_point(int axis, double value, double a, double b) noexcept {
    if (axis == 0)
        return {value, a, b};
    if (axis == 1)
        return {b, value, a};
    return {a, b, value};
}

} // namespace

TEST_CASE("noise/gradient3/reference", "[unit]") {
    const FpEnvGuard guard;
    static_assert(derive_key(42, "test.noise") == 0x40ce27ac9542856bULL);
    struct Case {
        math::Vec3d p;
        double value;
        double gx;
        double gy;
        double gz;
    };
    constexpr std::array<Case, 3> cases = {{
        {{0.5, 0.5, 0.5},
         -0x1.ee0a2e6d64d75p-4,
         0x1.7287a2d20ba18p-4,
         0x1.7287a2d20ba18p-4,
         -0x1.cf298b868e89ep-2},
        {{1.25, -2.75, 3.5},
         -0x1.ab5409797a45ep-5,
         -0x1.02ac253087735p+0,
         0x1.ea46b5125a006p-2,
         -0x1.3fb656d453a05p-1},
        {{-1000.125, 4096.75, 0.3125},
         0x1.5494f44f3100bp-2,
         -0x1.a83e33a9bbadcp-5,
         -0x1.206cc92424845p+0,
         -0x1.1160fff95e5eap-2},
    }};
    for (std::size_t i = 0; i < cases.size(); ++i) {
        CAPTURE(i);
        const auto s = noise::gradient3(derive_key(42, "test.noise"), cases[i].p);
        CHECK(double_bits(s.value) == double_bits(cases[i].value));
        CHECK(double_bits(s.grad.x) == double_bits(cases[i].gx));
        CHECK(double_bits(s.grad.y) == double_bits(cases[i].gy));
        CHECK(double_bits(s.grad.z) == double_bits(cases[i].gz));
    }
}

TEST_CASE("noise/gradient3/lattice_and_continuity", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.noise.continuity3");
    constexpr std::array<math::Vec3d, 12> lattice = {{
        {0.0, 0.0, 0.0},
        {1.0, 0.0, 0.0},
        {0.0, 1.0, 0.0},
        {0.0, 0.0, 1.0},
        {-1.0, 0.0, 0.0},
        {0.0, -1.0, 0.0},
        {0.0, 0.0, -1.0},
        {1.0, 1.0, 1.0},
        {-1.0, -1.0, -1.0},
        {7.0, -9.0, 11.0},
        {0x1p50, -0x1p50, 0x1p50},
        {-0x1p50, 0x1p50, -0x1p50},
    }};
    for (std::size_t i = 0; i < lattice.size(); ++i) {
        CAPTURE(i, lattice[i].x, lattice[i].y, lattice[i].z);
        const auto s = noise::gradient3(key, lattice[i]);
        CHECK(s.value == 0.0);
        check_sample_bounds(s);
    }

    constexpr double h = 1e-6;
    constexpr std::array<double, 7> boundaries = {-7.0, -2.0, -1.0, 0.0, 1.0, 3.0, 9.0};
    constexpr std::array<std::array<double, 2>, 2> others = {{{0.375, -0.625}, {-0.625, 0.375}}};
    for (int axis = 0; axis < 3; ++axis) {
        for (std::size_t i = 0; i < boundaries.size(); ++i) {
            for (std::size_t j = 0; j < others.size(); ++j) {
                const double b = boundaries[i];
                const double a = others[j][0];
                const double c = others[j][1];
                CAPTURE(axis, b, a, c);

                const auto left = noise::gradient3(key, axis_point(axis, b - h, a, c));
                const auto mid = noise::gradient3(key, axis_point(axis, b, a, c));
                const auto right = noise::gradient3(key, axis_point(axis, b + h, a, c));
                CHECK(math::abs(left.value - mid.value) <= 5e-5);
                CHECK(math::abs(right.value - mid.value) <= 5e-5);
                CHECK(math::abs(component(left.grad, axis) - component(mid.grad, axis)) <= 2e-4);
                CHECK(math::abs(component(right.grad, axis) - component(mid.grad, axis)) <= 2e-4);
                CHECK(math::abs(component(left.grad, (axis + 1) % 3) -
                                component(mid.grad, (axis + 1) % 3)) <= 2e-4);
                CHECK(math::abs(component(right.grad, (axis + 1) % 3) -
                                component(mid.grad, (axis + 1) % 3)) <= 2e-4);
                CHECK(math::abs(component(left.grad, (axis + 2) % 3) -
                                component(mid.grad, (axis + 2) % 3)) <= 2e-4);
                CHECK(math::abs(component(right.grad, (axis + 2) % 3) -
                                component(mid.grad, (axis + 2) % 3)) <= 2e-4);
                CHECK(math::abs((mid.value - left.value) / h - component(mid.grad, axis)) <= 5e-4);
                CHECK(math::abs((right.value - mid.value) / h - component(mid.grad, axis)) <= 5e-4);
            }
        }
    }
}

TEST_CASE("noise/gradient3/property", "[unit]") {
    const FpEnvGuard guard;
    const auto coord_key = derive_key(42, "test.gradient3.coords");
    const auto field_key = derive_key(42, "test.gradient3.field");
    bool ok = true;
    std::uint64_t first_bad = 0;
    math::Vec3d bad_position{};
    noise::Sample3 bad_sample{};
    double min_value = std::numeric_limits<double>::infinity();
    double max_value = -std::numeric_limits<double>::infinity();
    double max_gradient = 0.0;

    for (std::uint64_t i = 0; i < 1'000'000ULL; ++i) {
        const auto r0 = rand_u64(coord_key, 6 * i);
        const auto r1 = rand_u64(coord_key, 6 * i + 1);
        const auto r2 = rand_u64(coord_key, 6 * i + 2);
        const auto r3 = rand_u64(coord_key, 6 * i + 3);
        const auto r4 = rand_u64(coord_key, 6 * i + 4);
        const auto r5 = rand_u64(coord_key, 6 * i + 5);
        auto cell_x = static_cast<std::int64_t>(r0 & 0xfffULL) - 2048;
        auto cell_y = static_cast<std::int64_t>(r1 & 0xfffULL) - 2048;
        auto cell_z = static_cast<std::int64_t>(r2 & 0xfffULL) - 2048;
        double fx = u64_to_unit_f64(r3);
        double fy = u64_to_unit_f64(r4);
        double fz = u64_to_unit_f64(r5);
        switch (i & 7ULL) {
        case 0:
            fz = 0.0;
            break;
        case 1:
            fy = 0.0;
            fz = 0.0;
            break;
        case 2:
            cell_y = cell_x;
            cell_z = cell_x;
            fy = fx;
            fz = fx;
            break;
        case 3:
            fx = static_cast<double>(i & 3ULL) * 0.25;
            fy = static_cast<double>((i >> 2) & 3ULL) * 0.25;
            fz = static_cast<double>((i >> 4) & 3ULL) * 0.25;
            break;
        default:
            break;
        }
        const math::Vec3d p{static_cast<double>(cell_x) + fx, static_cast<double>(cell_y) + fy,
                            static_cast<double>(cell_z) + fz};
        const auto s = noise::gradient3(field_key, p);
        const double gradient = math::length(s.grad);
        const bool finite = std::isfinite(s.value) && std::isfinite(s.grad.x) &&
                            std::isfinite(s.grad.y) && std::isfinite(s.grad.z);
        const bool in_range = s.value >= -1.0 - kRangeSlack && s.value <= 1.0 + kRangeSlack;
        const bool bounded = gradient <= noise::kMaxGrad3;
        if (!(finite && in_range && bounded) && ok) {
            ok = false;
            first_bad = i;
            bad_position = p;
            bad_sample = s;
        }
        if (finite) {
            if (s.value < min_value)
                min_value = s.value;
            if (s.value > max_value)
                max_value = s.value;
            if (gradient > max_gradient)
                max_gradient = gradient;
        }
    }

    INFO("observed value range [" << std::setprecision(17) << min_value << ", " << max_value
                                  << "], maximum gradient " << max_gradient);
    if (!ok) {
        INFO("first failure at sample "
             << first_bad << " position (" << bad_position.x << ", " << bad_position.y << ", "
             << bad_position.z << ") value " << bad_sample.value << " gradient ("
             << bad_sample.grad.x << ", " << bad_sample.grad.y << ", " << bad_sample.grad.z << ")");
        FAIL("property corpus violation");
    }
    SUCCEED("1000000 samples finite, in range and within kMaxGrad3");
}

TEST_CASE("noise/gradient3/table_distribution", "[unit]") {
    const FpEnvGuard guard;
    constexpr int table[16][3] = {
        {1, 1, 0},  {-1, 1, 0},  {1, -1, 0}, {-1, -1, 0}, {1, 0, 1},  {-1, 0, 1},
        {1, 0, -1}, {-1, 0, -1}, {0, 1, 1},  {0, -1, 1},  {0, 1, -1}, {0, -1, -1},
        {1, 1, 0},  {0, -1, 1},  {-1, 1, 0}, {0, -1, -1},
    };
    constexpr std::uint64_t kSamples = 1'000'000ULL;
    const auto key = derive_key(42, "test.gradient3.distribution");
    std::array<std::uint64_t, 16> counts{};
    for (std::uint64_t i = 0; i < kSamples; ++i) {
        const auto x = static_cast<std::int64_t>(rand_u64(key, 3 * i) % 2097152ULL) - 1048576;
        const auto y = static_cast<std::int64_t>(rand_u64(key, 3 * i + 1) % 2097152ULL) - 1048576;
        const auto z = static_cast<std::int64_t>(rand_u64(key, 3 * i + 2) % 2097152ULL) - 1048576;
        const auto hash = hash_cell(key, x, y, z);
        ++counts[static_cast<std::size_t>(hash >> 60)];
    }

    bool buckets_ok = true;
    std::uint64_t nonzero_x = 0;
    std::uint64_t nonzero_y = 0;
    std::uint64_t nonzero_z = 0;
    std::int64_t signed_x = 0;
    std::int64_t signed_y = 0;
    std::int64_t signed_z = 0;
    std::uint64_t min_count = kSamples;
    std::uint64_t max_count = 0;
    for (std::size_t i = 0; i < counts.size(); ++i) {
        const auto count = counts[i];
        const auto signed_count = static_cast<std::int64_t>(count);
        const auto vx = static_cast<std::uint64_t>(table[i][0] != 0);
        const auto vy = static_cast<std::uint64_t>(table[i][1] != 0);
        const auto vz = static_cast<std::uint64_t>(table[i][2] != 0);
        nonzero_x += count * vx;
        nonzero_y += count * vy;
        nonzero_z += count * vz;
        signed_x += signed_count * static_cast<std::int64_t>(table[i][0]);
        signed_y += signed_count * static_cast<std::int64_t>(table[i][1]);
        signed_z += signed_count * static_cast<std::int64_t>(table[i][2]);
        if (count < min_count)
            min_count = count;
        if (count > max_count)
            max_count = count;
        if (count < 59500ULL || count > 65500ULL)
            buckets_ok = false;
    }
    const double n = static_cast<double>(kSamples);
    const double rate_x = static_cast<double>(nonzero_x) / n;
    const double rate_y = static_cast<double>(nonzero_y) / n;
    const double rate_z = static_cast<double>(nonzero_z) / n;
    const double mean_x = static_cast<double>(signed_x) / n;
    const double mean_y = static_cast<double>(signed_y) / n;
    const double mean_z = static_cast<double>(signed_z) / n;

    INFO("high-nibble counts range [" << min_count << ", " << max_count << "]");
    INFO("sampled nonzero rates x=" << rate_x << ", y=" << rate_y << ", z=" << rate_z);
    INFO("sampled component means x=" << mean_x << ", y=" << mean_y << ", z=" << mean_z);
    CHECK(buckets_ok);
    CHECK(math::abs(rate_x - 0.625) < 0.003);
    CHECK(math::abs(rate_y - 0.75) < 0.003);
    CHECK(math::abs(rate_z - 0.625) < 0.003);
    CHECK(math::abs(mean_x) < 0.005);
    CHECK(math::abs(mean_y) < 0.005);
    CHECK(math::abs(mean_z) < 0.005);
    SUCCEED("16-entry table sampled; repeated vectors bias y nonzero rate to 0.75 versus 0.625");
}

TEST_CASE("noise/gradient3/derivative", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.noise.derivative3");
    constexpr double h = 1e-5;
    constexpr double tolerance = 1e-6;
    Xoshiro256ss rng(0x6465726976617433ULL);
    bool ok = true;
    std::uint64_t first_bad = 0;
    math::Vec3d bad_position{};
    double bad_x_error = 0.0;
    double bad_y_error = 0.0;
    double bad_z_error = 0.0;
    double max_x_error = 0.0;
    double max_y_error = 0.0;
    double max_z_error = 0.0;

    for (std::uint64_t i = 0; i < 1024ULL; ++i) {
        const double x = 32.0 * uniform_f64(rng) - 16.0;
        const double y = 32.0 * uniform_f64(rng) - 16.0;
        const double z = 32.0 * uniform_f64(rng) - 16.0;
        const math::Vec3d p{x, y, z};
        const math::Vec3d pxp{x + h, y, z};
        const math::Vec3d pxm{x - h, y, z};
        const math::Vec3d pyp{x, y + h, z};
        const math::Vec3d pym{x, y - h, z};
        const math::Vec3d pzp{x, y, z + h};
        const math::Vec3d pzm{x, y, z - h};
        const bool distinct = pxp.x != p.x && pxm.x != p.x && pyp.y != p.y && pym.y != p.y &&
                              pzp.z != p.z && pzm.z != p.z;
        if (!distinct) {
            ok = false;
            first_bad = i;
            bad_position = p;
            break;
        }
        const auto c = noise::gradient3(key, p);
        const auto xp = noise::gradient3(key, pxp);
        const auto xm = noise::gradient3(key, pxm);
        const auto yp = noise::gradient3(key, pyp);
        const auto ym = noise::gradient3(key, pym);
        const auto zp = noise::gradient3(key, pzp);
        const auto zm = noise::gradient3(key, pzm);
        const double dx = (xp.value - xm.value) / (pxp.x - pxm.x);
        const double dy = (yp.value - ym.value) / (pyp.y - pym.y);
        const double dz = (zp.value - zm.value) / (pzp.z - pzm.z);
        const double ex = math::abs(dx - c.grad.x);
        const double ey = math::abs(dy - c.grad.y);
        const double ez = math::abs(dz - c.grad.z);
        if (ex > max_x_error)
            max_x_error = ex;
        if (ey > max_y_error)
            max_y_error = ey;
        if (ez > max_z_error)
            max_z_error = ez;
        if (!(ex <= tolerance && ey <= tolerance && ez <= tolerance) && ok) {
            ok = false;
            first_bad = i;
            bad_position = p;
            bad_x_error = ex;
            bad_y_error = ey;
            bad_z_error = ez;
        }
    }
    INFO("maximum central-difference errors: x " << std::setprecision(17) << max_x_error << ", y "
                                                 << max_y_error << ", z " << max_z_error);
    if (!ok) {
        INFO("first failure at sample " << first_bad << " position (" << bad_position.x << ", "
                                        << bad_position.y << ", " << bad_position.z << ") errors ("
                                        << bad_x_error << ", " << bad_y_error << ", " << bad_z_error
                                        << ")");
        FAIL("ordinary-coordinate central-difference violation");
    }
    SUCCEED("1024 samples within 1e-6 absolute error");
}

TEST_CASE("noise/gradient3/derivative_intermediate_and_large", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.noise.derivative3.large");
    constexpr std::array<math::Vec3d, 6> intermediate = {{
        {0x1p24 + 0.375, -0x1p24 + 0.625, 0x1p24 - 0.125},
        {-0x1p24 - 0.25, 0x1p24 - 0.125, 0x1p24 + 0.375},
        {0x1p32 + 0.375, -0x1p32 + 0.625, 0x1p32 - 0.125},
        {-0x1p32 + 0.625, 0x1p32 - 0.375, -0x1p32 - 0.25},
        {0x1p32 - 0.125, 0x1p32 + 0.375, -0x1p32 + 0.625},
        {-0x1p32 + 0.375, -0x1p32 - 0.25, 0x1p32 - 0.125},
    }};
    for (std::size_t i = 0; i < intermediate.size(); ++i) {
        const math::Vec3d p = intermediate[i];
        const double ulp = math::max(math::max(ulp_at(p.x), ulp_at(p.y)), ulp_at(p.z));
        const double step = math::max(1e-5, 16.0 * ulp);
        const math::Vec3d pxp{p.x + step, p.y, p.z};
        const math::Vec3d pxm{p.x - step, p.y, p.z};
        const math::Vec3d pyp{p.x, p.y + step, p.z};
        const math::Vec3d pym{p.x, p.y - step, p.z};
        const math::Vec3d pzp{p.x, p.y, p.z + step};
        const math::Vec3d pzm{p.x, p.y, p.z - step};
        REQUIRE(pxp.x != p.x);
        REQUIRE(pxm.x != p.x);
        REQUIRE(pyp.y != p.y);
        REQUIRE(pym.y != p.y);
        REQUIRE(pzp.z != p.z);
        REQUIRE(pzm.z != p.z);
        const double window_x = pxp.x - pxm.x;
        const double window_y = pyp.y - pym.y;
        const double window_z = pzp.z - pzm.z;
        const double eps = std::numeric_limits<double>::epsilon();
        const double tol_x = 1e-6 + 2000.0 * 0.25 * window_x * window_x + 256.0 * eps / window_x;
        const double tol_y = 1e-6 + 2000.0 * 0.25 * window_y * window_y + 256.0 * eps / window_y;
        const double tol_z = 1e-6 + 2000.0 * 0.25 * window_z * window_z + 256.0 * eps / window_z;
        CAPTURE(i, p.x, p.y, p.z, step, window_x, window_y, window_z, tol_x, tol_y, tol_z);

        const auto c = noise::gradient3(key, p);
        const auto xp = noise::gradient3(key, pxp);
        const auto xm = noise::gradient3(key, pxm);
        const auto yp = noise::gradient3(key, pyp);
        const auto ym = noise::gradient3(key, pym);
        const auto zp = noise::gradient3(key, pzp);
        const auto zm = noise::gradient3(key, pzm);
        const double dx = (xp.value - xm.value) / window_x;
        const double dy = (yp.value - ym.value) / window_y;
        const double dz = (zp.value - zm.value) / window_z;
        CHECK(math::abs(dx - c.grad.x) <= tol_x);
        CHECK(math::abs(dy - c.grad.y) <= tol_y);
        CHECK(math::abs(dz - c.grad.z) <= tol_z);
    }

    constexpr double base = 0x1p50;
    CHECK(base + 0.25 != base);
    CHECK(base - 0.25 != base);
    constexpr std::array<math::Vec3d, 12> exact = {{
        {base, base, base},
        {base, -base, base},
        {-base, base, -base},
        {-base, -base, -base},
        {base - 0.25, 0.25, -base + 0.75},
        {base - 0.25, base - 0.75, 0.25},
        {0.25, -base + 0.75, base - 0.25},
        {-base + 0.25, 0.25, base - 0.75},
        {-base + 0.25, -base + 0.75, 0.25},
        {0.25, base - 0.25, -base + 0.75},
        {base - 0.75, base - 0.25, base - 0.25},
        {-base + 0.75, -base + 0.25, -base + 0.25},
    }};
    for (std::size_t i = 0; i < exact.size(); ++i) {
        CAPTURE(i, exact[i].x, exact[i].y, exact[i].z);
        const auto s = noise::gradient3(key, exact[i]);
        check_sample_bounds(s);
        REQUIRE(same_bits(s, noise::gradient3(key, exact[i])));
    }

    struct LargeReference {
        math::Vec3d p;
        double value;
        double gx;
        double gy;
        double gz;
    };
    constexpr std::array<LargeReference, 4> large_references = {{
        {{base - 0.25, 0.25, -base + 0.75},
         0x1.3ba81d26ea742p-5,
         0x1.249be121ca2dfp-2,
         0x1.e424973b11920p-1,
         0x1.2e06545874fd1p-1},
        {{base - 0.25, base - 0.75, 0.25},
         -0x1.63f36da51f8d1p-2,
         -0x1.19912707f3c31p+0,
         -0x1.5baa61d286d83p-1,
         -0x1.2b38babe95479p-1},
        {{-base + 0.25, 0.25, base - 0.75},
         -0x1.c81e83923a005p-6,
         -0x1.485dda1dae187p+0,
         0x1.157de7b76be59p+0,
         -0x1.32846baf4b21bp-4},
        {{0.25, -base + 0.75, base - 0.25},
         -0x1.a1e508e08b329p-5,
         -0x1.5d7c5549e3ddfp+0,
         -0x1.69f7e096e340cp-3,
         -0x1.a2b182e64f686p-3},
    }};
    for (std::size_t i = 0; i < large_references.size(); ++i) {
        CAPTURE(i, large_references[i].p.x, large_references[i].p.y, large_references[i].p.z);
        const auto s = noise::gradient3(key, large_references[i].p);
        check_sample_bounds(s);
        CHECK(double_bits(s.value) == double_bits(large_references[i].value));
        CHECK(double_bits(s.grad.x) == double_bits(large_references[i].gx));
        CHECK(double_bits(s.grad.y) == double_bits(large_references[i].gy));
        CHECK(double_bits(s.grad.z) == double_bits(large_references[i].gz));
    }

    constexpr std::array<math::Vec3d, 4> large_lattice = {{
        {base, base, base},
        {base, -base, -base},
        {-base, base, -base},
        {-base, -base, base},
    }};
    for (std::size_t i = 0; i < large_lattice.size(); ++i) {
        CAPTURE(i, large_lattice[i].x, large_lattice[i].y, large_lattice[i].z);
        CHECK(noise::gradient3(key, large_lattice[i]).value == 0.0);
    }
}
