#include "terra/core/bits.h"
#include "terra/core/fp_env.h"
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

bool same_bits(const noise::Sample2& a, const noise::Sample2& b) {
    return double_bits(a.value) == double_bits(b.value) &&
           double_bits(a.grad.x) == double_bits(b.grad.x) &&
           double_bits(a.grad.y) == double_bits(b.grad.y);
}

void check_sample_bounds(const noise::Sample2& s) {
    REQUIRE(std::isfinite(s.value));
    REQUIRE(std::isfinite(s.grad.x));
    REQUIRE(std::isfinite(s.grad.y));
    CHECK(s.value >= -1.0 - kRangeSlack);
    CHECK(s.value <= 1.0 + kRangeSlack);
    CHECK(math::length(s.grad) <= noise::kMaxGrad2);
}

double ulp_at(double v) noexcept {
    int exponent = 0;
    (void)math::frexp(math::abs(v), &exponent);
    return math::ldexp(1.0, exponent - 53);
}

} // namespace

TEST_CASE("noise/gradient2/reference", "[unit]") {
    const FpEnvGuard guard;
    static_assert(derive_key(42, "test.noise") == 0x40ce27ac9542856bULL);
    struct Case {
        math::Vec2d p;
        double value;
        double gx;
        double gy;
    };
    constexpr std::array<Case, 3> cases = {{
        {{0.5, 0.5}, -0x1.52cf664144e19p-3, 0x1.fc371961e7526p-4, -0x1.9256496d81cbep-1},
        {{1.25, -2.75}, -0x1.30f89464470eep-3, 0x1.2aa970f331aa2p+0, -0x1.ef636309fbfdap+0},
        {{-1000.125, 4096.75}, -0x1.8a29ed21ea1a4p-2, 0x1.42e70f693660ap-6, 0x1.0b9a1ea1a6de0p+0},
    }};
    for (std::size_t i = 0; i < cases.size(); ++i) {
        CAPTURE(i);
        const auto s = noise::gradient2(derive_key(42, "test.noise"), cases[i].p);
        CHECK(double_bits(s.value) == double_bits(cases[i].value));
        CHECK(double_bits(s.grad.x) == double_bits(cases[i].gx));
        CHECK(double_bits(s.grad.y) == double_bits(cases[i].gy));
    }
}

TEST_CASE("noise/gradient2/lattice_and_continuity", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.noise.continuity");
    constexpr std::array<math::Vec2d, 10> lattice = {{
        {0.0, 0.0},
        {1.0, 0.0},
        {0.0, 1.0},
        {-1.0, 0.0},
        {0.0, -1.0},
        {1.0, 1.0},
        {-1.0, 1.0},
        {7.0, -9.0},
        {0x1p50, -0x1p50},
        {-0x1p50, 0x1p50},
    }};
    for (std::size_t i = 0; i < lattice.size(); ++i) {
        CAPTURE(i);
        const auto s = noise::gradient2(key, lattice[i]);
        CHECK(s.value == 0.0);
        check_sample_bounds(s);
    }

    constexpr double h = 1e-6;
    constexpr std::array<double, 7> boundaries = {-7.0, -2.0, -1.0, 0.0, 1.0, 3.0, 9.0};
    constexpr std::array<double, 2> others = {0.375, -0.625};
    for (std::size_t i = 0; i < boundaries.size(); ++i) {
        for (std::size_t j = 0; j < others.size(); ++j) {
            const double b = boundaries[i];
            const double other = others[j];
            CAPTURE(b, other);

            const auto xl = noise::gradient2(key, {b - h, other});
            const auto xm = noise::gradient2(key, {b, other});
            const auto xr = noise::gradient2(key, {b + h, other});
            CHECK(math::abs(xl.value - xm.value) <= 5e-5);
            CHECK(math::abs(xr.value - xm.value) <= 5e-5);
            CHECK(math::abs(xl.grad.x - xm.grad.x) <= 2e-4);
            CHECK(math::abs(xr.grad.x - xm.grad.x) <= 2e-4);
            CHECK(math::abs((xm.value - xl.value) / h - xm.grad.x) <= 5e-4);
            CHECK(math::abs((xr.value - xm.value) / h - xm.grad.x) <= 5e-4);
            CHECK(math::abs(xl.grad.y - xm.grad.y) <= 2e-4);
            CHECK(math::abs(xr.grad.y - xm.grad.y) <= 2e-4);

            const auto yl = noise::gradient2(key, {other, b - h});
            const auto ym = noise::gradient2(key, {other, b});
            const auto yr = noise::gradient2(key, {other, b + h});
            CHECK(math::abs(yl.value - ym.value) <= 5e-5);
            CHECK(math::abs(yr.value - ym.value) <= 5e-5);
            CHECK(math::abs(yl.grad.y - ym.grad.y) <= 2e-4);
            CHECK(math::abs(yr.grad.y - ym.grad.y) <= 2e-4);
            CHECK(math::abs((ym.value - yl.value) / h - ym.grad.y) <= 5e-4);
            CHECK(math::abs((yr.value - ym.value) / h - ym.grad.y) <= 5e-4);
            CHECK(math::abs(yl.grad.x - ym.grad.x) <= 2e-4);
            CHECK(math::abs(yr.grad.x - ym.grad.x) <= 2e-4);
        }
    }
}

TEST_CASE("noise/gradient2/periodic", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.noise.periodic");
    constexpr std::array<math::Vec2d, 4> positions = {{
        {0.375, -0.625},
        {-1.25, 3.75},
        {5.5, 2.25},
        {-7.125, -0.875},
    }};
    for (std::size_t i = 0; i < positions.size(); ++i) {
        CAPTURE(i);
        const auto plain = noise::gradient2(key, positions[i]);
        REQUIRE(same_bits(plain, noise::gradient2(key, positions[i], noise::Period2{0, 0})));
    }

    struct ShiftCase {
        math::Vec2d p;
        noise::Period2 period;
        math::Vec2d shift;
    };
    constexpr std::int64_t large = std::int64_t{1} << 40;
    constexpr std::array<ShiftCase, 17> cases = {{
        {{0.375, -0.625}, {7, 0}, {7, 0}},
        {{0.375, -0.625}, {7, 0}, {14, 0}},
        {{0.375, -0.625}, {0, 7}, {0, 7}},
        {{0.375, -0.625}, {0, 7}, {0, 21}},
        {{0.375, -0.625}, {7, 11}, {7, 11}},
        {{-1.25, 3.75}, {7, 11}, {21, 22}},
        {{0.375, -0.625}, {1, 0}, {1, 0}},
        {{0.375, -0.625}, {0, 1}, {0, 1}},
        {{0.375, -0.625}, {1, 1}, {1, 1}},
        {{0.375, -0.625}, {2, 0}, {2, 0}},
        {{0.375, -0.625}, {0, 2}, {0, 2}},
        {{0.375, -0.625}, {2, 2}, {2, 2}},
        {{0.25, 0.75}, {large, 0}, {large, 0}},
        {{0.25, 0.75}, {0, large}, {0, large}},
        {{0.25, 0.75}, {large, large}, {large, large}},
        {{-0.375, -0.875}, {5, 7}, {-10, 14}},
        {{-0.375, -0.875}, {5, 7}, {-10, 21}},
    }};
    for (std::size_t i = 0; i < cases.size(); ++i) {
        CAPTURE(i);
        const auto& item = cases[i];
        const math::Vec2d shifted{item.p.x + item.shift.x, item.p.y + item.shift.y};
        const auto a = noise::gradient2(key, item.p, item.period);
        const auto b = noise::gradient2(key, shifted, item.period);
        REQUIRE(same_bits(a, b));
    }
}

TEST_CASE("noise/gradient2/property", "[unit]") {
    const FpEnvGuard guard;
    const auto coord_key = derive_key(42, "test.gradient2.coords");
    const auto field_key = derive_key(42, "test.gradient2.field");
    bool ok = true;
    std::uint64_t first_bad = 0;
    math::Vec2d bad_position{};
    noise::Sample2 bad_sample{};
    double min_value = std::numeric_limits<double>::infinity();
    double max_value = -std::numeric_limits<double>::infinity();
    double max_gradient = 0.0;

    for (std::uint64_t i = 0; i < 1'000'000ULL; ++i) {
        const auto r0 = rand_u64(coord_key, 4 * i);
        const auto r1 = rand_u64(coord_key, 4 * i + 1);
        const auto r2 = rand_u64(coord_key, 4 * i + 2);
        const auto r3 = rand_u64(coord_key, 4 * i + 3);
        auto cell_x = static_cast<std::int64_t>(r0 & 0xfffULL) - 2048;
        auto cell_y = static_cast<std::int64_t>(r1 & 0xfffULL) - 2048;
        double fx = u64_to_unit_f64(r2);
        double fy = u64_to_unit_f64(r3);
        switch (i & 7ULL) {
        case 0:
            fy = 0.0;
            break;
        case 1:
            cell_y = cell_x;
            fy = fx;
            break;
        case 2:
            fx = static_cast<double>(i & 3ULL) * 0.25;
            fy = static_cast<double>((i >> 2) & 3ULL) * 0.25;
            break;
        default:
            break;
        }
        const math::Vec2d p{static_cast<double>(cell_x) + fx, static_cast<double>(cell_y) + fy};
        const auto s = noise::gradient2(field_key, p);
        const double gradient = math::length(s.grad);
        const bool finite =
            std::isfinite(s.value) && std::isfinite(s.grad.x) && std::isfinite(s.grad.y);
        const bool in_range = s.value >= -1.0 - kRangeSlack && s.value <= 1.0 + kRangeSlack;
        const bool bounded = gradient <= noise::kMaxGrad2;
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
             << first_bad << " position (" << bad_position.x << ", " << bad_position.y << ") value "
             << bad_sample.value << " gradient (" << bad_sample.grad.x << ", " << bad_sample.grad.y
             << ")");
        FAIL("property corpus violation");
    }
    SUCCEED("1000000 samples finite, in range and within kMaxGrad2");
}

TEST_CASE("noise/gradient2/derivative", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.noise.derivative");
    constexpr double h = 1e-5;
    constexpr double tolerance = 1e-6;
    Xoshiro256ss rng(0x64657269766174ULL);
    bool ok = true;
    std::uint64_t first_bad = 0;
    math::Vec2d bad_position{};
    double bad_x_error = 0.0;
    double bad_y_error = 0.0;
    double max_x_error = 0.0;
    double max_y_error = 0.0;

    for (std::uint64_t i = 0; i < 1024ULL; ++i) {
        const double x = 32.0 * uniform_f64(rng) - 16.0;
        const double y = 32.0 * uniform_f64(rng) - 16.0;
        const math::Vec2d p{x, y};
        const math::Vec2d pxp{x + h, y};
        const math::Vec2d pxm{x - h, y};
        const math::Vec2d pyp{x, y + h};
        const math::Vec2d pym{x, y - h};
        const bool distinct = pxp.x != p.x && pxm.x != p.x && pyp.y != p.y && pym.y != p.y;
        if (!distinct) {
            ok = false;
            first_bad = i;
            bad_position = p;
            break;
        }
        const auto c = noise::gradient2(key, p);
        const auto xp = noise::gradient2(key, pxp);
        const auto xm = noise::gradient2(key, pxm);
        const auto yp = noise::gradient2(key, pyp);
        const auto ym = noise::gradient2(key, pym);
        const double dx = (xp.value - xm.value) / (pxp.x - pxm.x);
        const double dy = (yp.value - ym.value) / (pyp.y - pym.y);
        const double ex = math::abs(dx - c.grad.x);
        const double ey = math::abs(dy - c.grad.y);
        if (ex > max_x_error)
            max_x_error = ex;
        if (ey > max_y_error)
            max_y_error = ey;
        if (!(ex <= tolerance && ey <= tolerance) && ok) {
            ok = false;
            first_bad = i;
            bad_position = p;
            bad_x_error = ex;
            bad_y_error = ey;
        }
    }
    INFO("maximum central-difference errors: x " << std::setprecision(17) << max_x_error << ", y "
                                                 << max_y_error);
    if (!ok) {
        INFO("first failure at sample " << first_bad << " position (" << bad_position.x << ", "
                                        << bad_position.y << ") errors (" << bad_x_error << ", "
                                        << bad_y_error << ")");
        FAIL("ordinary-coordinate central-difference violation");
    }
    SUCCEED("1024 samples within 1e-6 absolute error");
}

TEST_CASE("noise/gradient2/derivative_intermediate_and_large", "[unit]") {
    const FpEnvGuard guard;
    const auto key = derive_key(42, "test.noise.derivative.large");
    constexpr std::array<math::Vec2d, 4> intermediate = {{
        {0x1p24 + 0.375, -0x1p24 + 0.625},
        {-0x1p24 - 0.25, 0x1p24 - 0.125},
        {0x1p32 + 0.375, -0x1p32 + 0.625},
        {-0x1p32 + 0.625, 0x1p32 - 0.375},
    }};
    for (std::size_t i = 0; i < intermediate.size(); ++i) {
        const math::Vec2d p = intermediate[i];
        const double ulp = math::max(ulp_at(p.x), ulp_at(p.y));
        const double step = math::max(1e-5, 16.0 * ulp);
        const math::Vec2d pxp{p.x + step, p.y};
        const math::Vec2d pxm{p.x - step, p.y};
        const math::Vec2d pyp{p.x, p.y + step};
        const math::Vec2d pym{p.x, p.y - step};
        REQUIRE(pxp.x != p.x);
        REQUIRE(pxm.x != p.x);
        REQUIRE(pyp.y != p.y);
        REQUIRE(pym.y != p.y);
        const double window_x = pxp.x - pxm.x;
        const double window_y = pyp.y - pym.y;
        const double eps = std::numeric_limits<double>::epsilon();
        const double tol_x = 1e-6 + 2000.0 * 0.25 * window_x * window_x + 256.0 * eps / window_x;
        const double tol_y = 1e-6 + 2000.0 * 0.25 * window_y * window_y + 256.0 * eps / window_y;
        CAPTURE(i, p.x, p.y, step, window_x, window_y, tol_x, tol_y);

        const auto c = noise::gradient2(key, p);
        const auto xp = noise::gradient2(key, pxp);
        const auto xm = noise::gradient2(key, pxm);
        const auto yp = noise::gradient2(key, pyp);
        const auto ym = noise::gradient2(key, pym);
        const double dx = (xp.value - xm.value) / window_x;
        const double dy = (yp.value - ym.value) / window_y;
        CHECK(math::abs(dx - c.grad.x) <= tol_x);
        CHECK(math::abs(dy - c.grad.y) <= tol_y);
    }

    constexpr double base = 0x1p50;
    CHECK(base + 0.25 != base);
    CHECK(base - 0.25 != base);
    constexpr std::array<math::Vec2d, 12> exact = {{
        {base, base},
        {base, -base},
        {-base, base},
        {-base, -base},
        {base - 0.25, 0.25},
        {base - 0.25, base - 0.75},
        {base - 0.75, 0.25},
        {-base + 0.25, 0.25},
        {-base + 0.25, -base + 0.75},
        {0.25, base - 0.25},
        {0.25, -base + 0.75},
        {-base + 0.75, -base + 0.25},
    }};
    for (std::size_t i = 0; i < exact.size(); ++i) {
        CAPTURE(i, exact[i].x, exact[i].y);
        const auto s = noise::gradient2(key, exact[i]);
        check_sample_bounds(s);
        REQUIRE(same_bits(s, noise::gradient2(key, exact[i])));
    }

    struct LargeReference {
        math::Vec2d p;
        double value;
        double gx;
        double gy;
    };
    constexpr std::array<LargeReference, 4> large_references = {{
        {{base - 0.25, 0.25}, -0x1.2b2d9f9d3660ep-5, 0x1.98cf721785c8ep+0, 0x1.7311e59dbbd09p-8},
        {{base - 0.25, base - 0.75},
         0x1.e7aa470527dddp-2,
         -0x1.9ab62786aa0b9p+0,
         0x1.3e8766054aaf0p-3},
        {{-base + 0.25, 0.25}, -0x1.832bddd744e11p-3, 0x1.f330a38e57baep-1, -0x1.a5686dbc178d5p+0},
        {{0.25, base - 0.25}, 0x1.9de3ed6b640fep-2, 0x1.dea3d13198465p-1, 0x1.69ad2390f68eap-3},
    }};
    for (std::size_t i = 0; i < large_references.size(); ++i) {
        CAPTURE(i, large_references[i].p.x, large_references[i].p.y);
        const auto s = noise::gradient2(key, large_references[i].p);
        check_sample_bounds(s);
        CHECK(double_bits(s.value) == double_bits(large_references[i].value));
        CHECK(double_bits(s.grad.x) == double_bits(large_references[i].gx));
        CHECK(double_bits(s.grad.y) == double_bits(large_references[i].gy));
    }

    for (int axis = 0; axis < 2; ++axis) {
        for (int sign = -1; sign <= 1; sign += 2) {
            const double v = static_cast<double>(sign) * base;
            const math::Vec2d p = axis == 0 ? math::Vec2d{v, v} : math::Vec2d{v, 0.0};
            CAPTURE(axis, sign);
            CHECK(noise::gradient2(key, p).value == 0.0);
        }
    }
}
