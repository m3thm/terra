#pragma once
#include "terra/core/bits.h"
#include <cerrno>
#include <cmath>
#include <concepts>
#include <utility>

namespace terra::math {
template <class T>
concept Real = std::same_as<T, double> || std::same_as<T, float>;
namespace impl {
template <Real T> inline T rounded(double x) noexcept {
    if (std::isnan(x)) {
        if constexpr (std::same_as<T, float>)
            return bits_float(0x7fc00000U);
        else
            return canonical_nan_f64();
    }
    return static_cast<T>(x);
}
} // namespace impl
#define TERRA_UNARY(name)                                                                          \
    namespace impl {                                                                               \
    double det_##name(double);                                                                     \
    }                                                                                              \
    template <Real T> inline T name(T x) noexcept {                                                \
        return impl::rounded<T>(impl::det_##name(x));                                              \
    }
#define TERRA_BINARY(name)                                                                         \
    namespace impl {                                                                               \
    double det_##name(double, double);                                                             \
    }                                                                                              \
    template <Real T> inline T name(T x, T y) noexcept {                                           \
        return impl::rounded<T>(impl::det_##name(x, y));                                           \
    }
TERRA_UNARY(sin)
TERRA_UNARY(cos)
TERRA_UNARY(tan)
TERRA_UNARY(asin)
TERRA_UNARY(acos)
TERRA_UNARY(atan)
TERRA_UNARY(exp)
TERRA_UNARY(exp2)
TERRA_UNARY(log)
TERRA_UNARY(log2)
TERRA_UNARY(cbrt)
TERRA_BINARY(atan2)
TERRA_BINARY(pow)
TERRA_BINARY(hypot)
#undef TERRA_UNARY
#undef TERRA_BINARY

template <Real T> inline std::pair<T, T> sincos(T x) noexcept { // terra-det-allow(public API)
    return {math::sin(x), math::cos(x)};
}

template <Real T> inline T sqrt(T x) noexcept {
    return impl::rounded<T>(x < 0 ? canonical_nan_f64() : std::sqrt(double{x}));
}

template <Real T> inline T abs(T x) noexcept {
    return impl::rounded<T>(std::abs(double{x}));
}

template <Real T> inline T floor(T x) noexcept {
    return impl::rounded<T>(std::floor(double{x}));
}

template <Real T> inline T ceil(T x) noexcept {
    return impl::rounded<T>(std::ceil(double{x}));
}

template <Real T> inline T trunc(T x) noexcept {
    return impl::rounded<T>(std::trunc(double{x}));
}

template <Real T> inline T copysign(T x, T y) noexcept {
    return impl::rounded<T>(std::copysign(double{x}, double{y}));
}

template <Real T> inline T scalbn(T x, int n) noexcept {
    const int saved = errno;
    auto y = std::scalbn(double{x}, n);
    errno = saved;
    return impl::rounded<T>(y);
}

template <Real T> inline T ldexp(T x, int n) noexcept {
    return math::scalbn(x, n);
}

template <Real T> inline T frexp(T x, int* n) noexcept {
    *n = 0;
    return impl::rounded<T>(std::isfinite(x) ? std::frexp(double{x}, n) : double{x});
}

template <Real T> inline T min(T a, T b) noexcept {
    return impl::rounded<T>(std::isnan(a) || std::isnan(b)
                                ? canonical_nan_f64()
                                : (a < b || (a == b && std::signbit(a)) ? a : b));
}

template <Real T> inline T max(T a, T b) noexcept {
    return impl::rounded<T>(std::isnan(a) || std::isnan(b)
                                ? canonical_nan_f64()
                                : (a > b || (a == b && !std::signbit(a)) ? a : b));
}

template <Real T> inline T clamp(T x, T lo, T hi) noexcept {
    return math::min(hi, math::max(lo, x));
}

template <Real T> inline T lerp(T a, T b, T t) noexcept {
    if (t == 0)
        return impl::rounded<T>(a);
    if (t == 1)
        return impl::rounded<T>(b);
    return impl::rounded<T>((1.0 - t) * a + double{t} * b);
}

template <Real T> inline T smoothstep(T x) noexcept {
    const double t = math::clamp(double{x}, 0.0, 1.0);
    return impl::rounded<T>(t * t * (3 - 2 * t));
}

template <Real T> inline T smootherstep(T x) noexcept {
    const double t = math::clamp(double{x}, 0.0, 1.0);
    return impl::rounded<T>(t * t * t * (t * (6 * t - 15) + 10));
}

template <Real T> inline T fract(T x) noexcept {
    const double f = double{x} - math::floor(double{x});
    return impl::rounded<T>(static_cast<T>(f) == 1 ? 0.0 : f);
}

// Finite x, positive period. Binary long division avoids a huge quotient.
template <Real T> inline T wrap(T x, T period) noexcept {
    if (!std::isfinite(x) || !std::isfinite(period) || !(period > 0))
        return impl::rounded<T>(canonical_nan_f64());
    double r = math::abs(double{x}), d = period;
    while (d <= r * 0.5)
        d *= 2;
    while (d >= period) {
        if (r >= d)
            r -= d;
        if (d == period)
            break;
        d *= 0.5;
    }
    if (x < 0 && r != 0)
        r = period - r;
    return static_cast<T>(r) == period ? T{0} : static_cast<T>(r);
}

template <Real T> inline T deg_to_rad(T x) noexcept {
    return impl::rounded<T>(x * 0x1.1df46a2529d39p-6);
}

template <Real T> inline T rad_to_deg(T x) noexcept {
    return impl::rounded<T>(x * 0x1.ca5dc1a63c1f8p+5);
}
} // namespace terra::math
