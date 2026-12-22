#pragma once
#include "terra/core/math/detmath.h"
namespace terra::math {
struct DD {
    double hi, lo;
};

inline DD two_sum(double a, double b) noexcept {
    const double s = a + b, v = s - a;
    return {s, (a - (s - v)) + (b - v)};
}

inline DD two_prod(double a, double b) noexcept {
    const double product = a * b;
    if (!std::isfinite(product) || product == 0)
        return {impl::rounded<double>(product), 0};
    int i, j;
    const double x = math::frexp(a, &i), y = math::frexp(b, &j);
    const double cx = 0x1.0000002p27 * x, cy = 0x1.0000002p27 * y;
    const double hx = cx - (cx - x), hy = cy - (cy - y);
    const double lx = x - hx, ly = y - hy;
    const double p = x * y;
    const double err = (((hx * hy - p) + hx * ly) + lx * hy) + lx * ly;
    return {product, math::ldexp(err, i + j)};
}

inline DD dd_add(DD a, DD b) noexcept {
    auto s = two_sum(a.hi, b.hi);
    auto t = two_sum(a.lo, b.lo);
    auto u = two_sum(s.hi, s.lo + t.hi);
    return two_sum(u.hi, u.lo + t.lo);
}

inline DD dd_mul(DD a, DD b) noexcept {
    auto p = two_prod(a.hi, b.hi);
    return two_sum(p.hi, p.lo + (a.hi * b.lo + a.lo * b.hi) + a.lo * b.lo);
}

inline double dd_to_double(DD d) noexcept {
    return d.hi + d.lo;
}
} // namespace terra::math
