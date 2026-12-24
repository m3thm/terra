#include "properties.h"
#include "terra/core/math/dd.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <numbers>
#include <stdexcept>
using namespace terra;
namespace m = terra::math;
TEST_CASE("core/math/reference", "[math]") {
    std::ifstream f(TERRA_ULP_FILE, std::ios::binary);
    auto read = [&]<class T>(T& value) {
        if (!f.read(reinterpret_cast<char*>(&value), sizeof(value)))
            throw std::runtime_error("Missing or incomplete math.bin");
        value = from_le(value);
    };
    std::uint32_t count{};
    read(count);
    REQUIRE(count >= 2048);
    auto run = [&](const char* name, auto port, auto lib, std::uint64_t bound) {
        std::uint64_t worst = 0, sanity = 0, full = 0;
        for (std::uint32_t i = 0; i < count; ++i) {
            std::uint64_t a, b, c;
            read(a);
            read(b);
            read(c);
            const double x = bits_double(a), y = bits_double(b), z = bits_double(c);
            const double result = port(x, y);
            const auto dist = test::ulp_distance(result, z);
            if (dist > bound && dist > worst)
                std::cerr << name << " " << std::hexfloat << x << " " << y << " got " << result
                          << " expected " << z << "\n";
            worst = std::max(worst, dist);
            full = std::max(full, test::ulp_distance(result, lib(x, y)));
        }
        for (int k = 1; k <= 256; ++k) {
            const double u = k * 0x1p-8;
            sanity = std::max(sanity, test::ulp_distance(port(u, 1. + u), lib(u, 1. + u)));
        }
        std::cout << name << " reference " << worst << " libm grid " << sanity << " full libm "
                  << full << "\n";
        INFO(name);
        CHECK(worst <= bound);
        CHECK(sanity <= 2);
    };
#define UNARY(fn, n)                                                                               \
    run(                                                                                           \
        #fn, [](double x, double) { return m::fn(x); },                                            \
        [](double x, double) { return std::fn(x); }, n)
#define BINARY(fn)                                                                                 \
    run(                                                                                           \
        #fn, [](double x, double y) { return m::fn(x, y); },                                       \
        [](double x, double y) { return std::fn(x, y); }, 1)
    UNARY(sin, 1);
    UNARY(cos, 1);
    UNARY(tan, 1);
    UNARY(asin, 1);
    UNARY(acos, 1);
    UNARY(atan, 1);
    BINARY(atan2);
    UNARY(exp, 1);
    UNARY(exp2, 1);
    UNARY(log, 1);
    UNARY(log2, 1);
    BINARY(pow);
    UNARY(cbrt, 1);
    BINARY(hypot);
    UNARY(sqrt, 0);
#undef UNARY
#undef BINARY
    CHECK(f.peek() == std::char_traits<char>::eof());
}
TEST_CASE("core/math/special", "[math]") {
    constexpr double inf = std::numeric_limits<double>::infinity();
    const double nan = bits_double(0xfff8000000001234ULL);
    for (double z : {m::sin(inf), m::cos(nan), m::tan(-inf), m::asin(2.), m::acos(-2.),
                     m::atan(nan), m::atan2(nan, 0.), m::sqrt(-1.), m::log(-1.), m::log2(-1.),
                     m::pow(-1., 0.5), m::exp(nan), m::exp2(nan), m::cbrt(nan), m::hypot(nan, 1.)})
        CHECK(double_bits(z) == 0x7ff8000000000000ULL);
    for (double z :
         {m::sin(-0.), m::tan(-0.), m::atan(-0.), m::asin(-0.), m::sqrt(-0.), m::cbrt(-0.),
          m::atan2(-0., 1.), m::pow(-0., 3.), m::min(0., -0.), m::copysign(1. - 1., -1.)})
        CHECK((std::signbit(z) && z == 0.));
    CHECK(m::log(0.) == -inf);
    CHECK(m::pow(nan, 0.) == 1.);
    CHECK(m::pow(-0., -3.) == -inf);
    CHECK(m::hypot(inf, nan) == inf);
    CHECK(m::exp(1000.) == inf);
    CHECK(m::exp2(-1075.) == 0.);
    CHECK(m::exp2(-1074.) == bits_double(1));
    CHECK(float_bits(m::log(-1.0F)) == 0x7fc00000U);
    CHECK(m::sin(0.5F) == static_cast<float>(m::sin(0.5)));
    const auto [s, c] = m::sincos(1.e300);
    CHECK(s == m::sin(1.e300));
    CHECK(c == m::cos(1.e300));
}
TEST_CASE("core/math/helpers", "[math]") {
    int e = 0;
    const auto t = m::frexp(3., &e);
    CHECK(m::ldexp(t, e) == 3.);
    CHECK(m::scalbn(1., -1) == 0.5);
    CHECK(m::abs(-3.) == 3.);
    CHECK(m::floor(-0.25) == -1.);
    CHECK(m::ceil(0.25) == 1.);
    CHECK(m::trunc(-1.5) == -1.);
    CHECK(m::fract(-0.25) == 0.75);
    CHECK(m::wrap(-9.5, 4.) == 2.5);
    CHECK(m::wrap(0x1p100, 3.) == 1.);
    CHECK(m::clamp(3., -1., 1.) == 1.);
    CHECK(m::lerp(1.e300, -1.e300, 1.) == -1.e300);
    CHECK(m::lerp(3., 4., 0.) == 3.);
    CHECK(m::smoothstep(0.25) == 0.15625);
    CHECK(m::smootherstep(0.25) == 0.103515625);
    CHECK(m::deg_to_rad(180.) == std::numbers::pi);
    CHECK(m::rad_to_deg(std::numbers::pi) == 180.);
}
TEST_CASE("core/math/dd", "[math]") {
    auto sum = m::two_sum(0x1p53, 1.);
    CHECK(sum.lo == 1.);
    CHECK(m::dd_to_double(m::dd_add(sum, {-0x1p53, 0.})) == 1.);
    auto p = m::two_prod(1. + 0x1p-27, 1. - 0x1p-27);
    CHECK(p.hi == 1.);
    CHECK(p.lo == -0x1p-54);
    CHECK(m::dd_mul(p, {2., 0.}).lo == -0x1p-53);
    CHECK(m::two_prod(0x1.0000002p1000, 0x1.ffffffcp-1001).lo == -0x1p-54);
}

TEST_CASE("core/math/float_wrappers", "[math]") {
    constexpr float x = 0.375F, y = 0.625F;
    constexpr double a = static_cast<double>(x), b = static_cast<double>(y);
    auto check = [](float actual, double reference) {
        CHECK(float_bits(actual) == float_bits(static_cast<float>(reference)));
    };
    check(m::sin(x), m::sin(a));
    check(m::cos(x), m::cos(a));
    check(m::tan(x), m::tan(a));
    check(m::asin(x), m::asin(a));
    check(m::acos(x), m::acos(a));
    check(m::atan(x), m::atan(a));
    check(m::exp(x), m::exp(a));
    check(m::exp2(x), m::exp2(a));
    check(m::log(x), m::log(a));
    check(m::log2(x), m::log2(a));
    check(m::cbrt(x), m::cbrt(a));
    check(m::sqrt(x), m::sqrt(a));
    check(m::abs(x), m::abs(a));
    check(m::floor(x), m::floor(a));
    check(m::ceil(x), m::ceil(a));
    check(m::trunc(x), m::trunc(a));
    check(m::smoothstep(x), m::smoothstep(a));
    check(m::smootherstep(x), m::smootherstep(a));
    check(m::fract(x), m::fract(a));
    check(m::deg_to_rad(x), m::deg_to_rad(a));
    check(m::rad_to_deg(x), m::rad_to_deg(a));
    check(m::atan2(x, y), m::atan2(a, b));
    check(m::pow(x, y), m::pow(a, b));
    check(m::hypot(x, y), m::hypot(a, b));
    check(m::copysign(x, y), m::copysign(a, b));
    check(m::min(x, y), m::min(a, b));
    check(m::max(x, y), m::max(a, b));
    check(m::wrap(x, y), m::wrap(a, b));
    check(m::clamp(x, 0.0F, y), m::clamp(a, 0.0, b));
    check(m::lerp(x, y, x), m::lerp(a, b, a));
    check(m::scalbn(x, 2), m::scalbn(a, 2));
    check(m::ldexp(x, 2), m::ldexp(a, 2));
    int i = 0, j = 0;
    check(m::frexp(x, &i), m::frexp(a, &j));
    CHECK(i == j);
    auto [s, c] = m::sincos(x);
    check(s, m::sin(a));
    check(c, m::cos(a));
}

TEST_CASE("math/pow/special_values", "[unit][math]") {
    namespace m = terra::math;
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();

    // NaN base: NaN for any y except 0, whatever the sign of y.
    for (double y : {-1e300, -2.0, -1.0, -0.5, 0.5, 1.0, 2.0, 1e300})
        CHECK(std::isnan(m::pow(nan, y)));
    CHECK(m::pow(nan, 0.0) == 1.0);
    CHECK(m::pow(1.0, nan) == 1.0);

    CHECK(m::pow(0.0, -1.0) == inf);
    CHECK(m::pow(-0.0, -1.0) == -inf); 
    CHECK(m::pow(-0.0, -2.0) == inf);

    CHECK(m::pow(inf, -1.0) == 0.0);
    CHECK(std::signbit(m::pow(-inf, -1.0)));
}
