#pragma once
#include "terra/core/platform.h"
#include <concepts>
#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace terra {
using std::bit_cast;
using std::countl_zero;
using std::countr_zero;
using std::popcount;
using std::rotl;
using std::rotr;

// platform.h rejects big-endian hosts.
template <std::integral T> constexpr T to_le(T value) noexcept {
    return value;
}
template <std::integral T> constexpr T from_le(T value) noexcept {
    return value;
}

struct WideProduct {
    std::uint64_t hi, lo;
};
inline WideProduct mul_u64_u64(std::uint64_t a, std::uint64_t b) noexcept {
#if defined(_MSC_VER) && defined(TERRA_ARCH_X64)
    std::uint64_t hi;
    const auto lo = _umul128(a, b, &hi);
    return {hi, lo};
#elif defined(_MSC_VER)
    return {__umulh(a, b), a * b};
#else
    __extension__ using Wide = unsigned __int128;
    const auto p = static_cast<Wide>(a) * b;
    return {static_cast<std::uint64_t>(p >> 64), static_cast<std::uint64_t>(p)};
#endif
}
inline std::uint64_t mul_hi_u64(std::uint64_t a, std::uint64_t b) noexcept {
#if defined(_MSC_VER)
    return __umulh(a, b);
#else
    return mul_u64_u64(a, b).hi;
#endif
}
constexpr auto float_bits(float v) noexcept {
    return bit_cast<std::uint32_t>(v);
}
constexpr auto double_bits(double v) noexcept {
    return bit_cast<std::uint64_t>(v);
}
constexpr auto bits_float(std::uint32_t v) noexcept {
    return bit_cast<float>(v);
}
constexpr auto bits_double(std::uint64_t v) noexcept {
    return bit_cast<double>(v);
}
constexpr double canonical_nan_f64() noexcept {
    return bits_double(0x7ff8000000000000ULL);
}
} // namespace terra
