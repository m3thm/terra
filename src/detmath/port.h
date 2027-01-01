#pragma once
#include "terra/core/bits.h"
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <limits>
namespace terra::math::impl {
using std::fabs;
using std::floor;
using std::isnan;
using std::scalbn;
using std::sqrt;
inline constexpr double inf = std::numeric_limits<double>::infinity();

inline constexpr auto asuint64(double x) {
    return double_bits(x);
}

inline constexpr auto asdouble(std::uint64_t u) {
    return bits_double(u);
}

inline constexpr double eval_as_double(double x) {
    return x;
}

inline constexpr bool predict_false(bool b) {
    return b;
}

inline constexpr double kernel_math_oflow(unsigned s) {
    return s ? -inf : inf;
}

inline constexpr double kernel_math_uflow(unsigned s) {
    return s ? -0.0 : 0.0;
}

inline constexpr double kernel_math_divzero(unsigned s) {
    return s ? -inf : inf;
}
inline constexpr double kernel_math_invalid(double) {
    return canonical_nan_f64();
}

#define GET_HIGH_WORD(h, x) (h) = static_cast<decltype(h)>(asuint64(x) >> 32)
#define GET_LOW_WORD(l, x) (l) = static_cast<decltype(l)>(asuint64(x))
#define EXTRACT_WORDS(h, l, x)                                                                     \
    do {                                                                                           \
        GET_HIGH_WORD(h, x);                                                                       \
        GET_LOW_WORD(l, x);                                                                        \
    } while (false)
#define SET_LOW_WORD(x, v) (x) = asdouble((asuint64(x) & 0xffffffff00000000ULL) | (v))
int kernel_rem_pio2(double, double*);
int kernel_rem_pio2_large(double*, double*, int, int, int);
double kernel_sin(double, double, int);
double kernel_cos(double, double);
double kernel_tan(double, double, int);
double det_atan(double);
} // namespace terra::math::impl
