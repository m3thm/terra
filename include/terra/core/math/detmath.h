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
        return impl::rounded<T>(impl::det_##name(static_cast<double>(x)));                         \
    }
#define TERRA_BINARY(name)                                                                         \
    namespace impl {                                                                               \
    double det_##name(double, double);                                                             \
    }                                                                                              \
    template <Real T> inline T name(T x, T y) noexcept {                                           \
        return impl::rounded<T>(impl::det_##name(static_cast<double>(x), static_cast<double>(y))); \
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
    return impl::rounded<T>(x < 0 ? canonical_nan_f64() : std::sqrt(static_cast<double>(x)));
}

template <Real T> inline T abs(T x) noexcept {
    return impl::rounded<T>(std::abs(static_cast<double>(x)));
}

template <Real T> inline T floor(T x) noexcept {
    return impl::rounded<T>(std::floor(static_cast<double>(x)));
}

template <Real T> inline T ceil(T x) noexcept {
    return impl::rounded<T>(std::ceil(static_cast<double>(x)));
}

template <Real T> inline T trunc(T x) noexcept {
    return impl::rounded<T>(std::trunc(static_cast<double>(x)));
}

template <Real T> inline T copysign(T x, T y) noexcept {
    return impl::rounded<T>(std::copysign(static_cast<double>(x), static_cast<double>(y)));
}

template <Real T> inline T scalbn(T x, int n) noexcept {
    const int saved = errno;
    auto y = std::scalbn(static_cast<double>(x), n);
    errno = saved;
    return impl::rounded<T>(y);
}

template <Real T> inline T ldexp(T x, int n) noexcept {
    return math::scalbn(x, n);
}

template <Real T> inline T frexp(T x, int* n) noexcept {
    *n = 0;
    return impl::rounded<T>(std::isfinite(x) ? std::frexp(static_cast<double>(x), n)
                                             : static_cast<double>(x));
}

template <Real T> inline T min(T a, T b) noexcept {
    return impl::rounded<T>(std::isnan(a) || std::isnan(b)
                                ? canonical_nan_f64()
                                : (a < b || (a == b && std::signbit(a)) ? static_cast<double>(a)
                                                                        : static_cast<double>(b)));
}

template <Real T> inline T max(T a, T b) noexcept {
    return impl::rounded<T>(std::isnan(a) || std::isnan(b)
                                ? canonical_nan_f64()
                                : (a > b || (a == b && !std::signbit(a)) ? static_cast<double>(a)
                                                                         : static_cast<double>(b)));
}

template <Real T> inline T clamp(T x, T lo, T hi) noexcept {
    return math::min(hi, math::max(lo, x));
}

template <Real T> inline T lerp(T a, T b, T t) noexcept {
    const double start = static_cast<double>(a), end = static_cast<double>(b),
                 weight = static_cast<double>(t);
    if (t == 0)
        return impl::rounded<T>(start);
    if (t == 1)
        return impl::rounded<T>(end);
    return impl::rounded<T>((1.0 - weight) * start + weight * end);
}

template <Real T> inline T smoothstep(T x) noexcept {
    const double t = math::clamp(static_cast<double>(x), 0.0, 1.0);
    return impl::rounded<T>(t * t * (3 - 2 * t));
}

template <Real T> inline T smootherstep(T x) noexcept {
    const double t = math::clamp(static_cast<double>(x), 0.0, 1.0);
    return impl::rounded<T>(t * t * t * (t * (6 * t - 15) + 10));
}

template <Real T> inline T fract(T x) noexcept {
    const double f = static_cast<double>(x) - math::floor(static_cast<double>(x));
    return impl::rounded<T>(static_cast<T>(f) == 1 ? 0.0 : f);
}

// Finite x, positive period. Binary long division avoids a huge quotient.
template <Real T> inline T wrap(T x, T period) noexcept {
    if (!std::isfinite(x) || !std::isfinite(period) || !(period > 0))
        return impl::rounded<T>(canonical_nan_f64());
    const double width = static_cast<double>(period);
    double r = math::abs(static_cast<double>(x)), d = width;
    while (d <= r * 0.5)
        d *= 2;
    while (d >= width) {
        if (r >= d)
            r -= d;
        if (d == width)
            break;
        d *= 0.5;
    }
    if (x < 0 && r != 0)
        r = width - r;
    return static_cast<T>(r) == period ? T{0} : static_cast<T>(r);
}

template <Real T> inline T deg_to_rad(T x) noexcept {
    return impl::rounded<T>(static_cast<double>(x) * 0x1.1df46a2529d39p-6);
}

template <Real T> inline T rad_to_deg(T x) noexcept {
    return impl::rounded<T>(static_cast<double>(x) * 0x1.ca5dc1a63c1f8p+5);
}
} // namespace terra::math
