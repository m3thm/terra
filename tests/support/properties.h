#pragma once
#include "terra/core/bits.h"
#include "terra/core/hash.h"
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <concepts>
#include <limits>

namespace terra::test {
template <class T>
concept Real = std::same_as<T, float> || std::same_as<T, double>;

template <Real T> constexpr auto bits(T x) {
    if constexpr (std::same_as<T, float>)
        return float_bits(x);
    else
        return double_bits(x);
}

template <Real T> constexpr bool same_bits(T a, T b) {
    return bits(a) == bits(b);
}

template <Real T> constexpr std::uint64_t ulp_distance(T a, T b) {
    if (a != a || b != b)
        return UINT64_MAX;
    if (a == b)
        return 0;
    constexpr auto max = std::numeric_limits<T>::max();
    if (a > max || a < -max || b > max || b < -max)
        return UINT64_MAX;
    auto key = [](T x) {
        using U = decltype(bits(x));
        constexpr U sign = U{1} << (std::numeric_limits<U>::digits - 1);
        const U u = bits(x);
        return (u & sign) ? sign - (u - sign) : sign + u;
    };
    const auto x = key(a), y = key(b);
    return x > y ? x - y : y - x;
}

// F5 will supply the shared production implementation.
class TestInputs {
    std::array<std::uint64_t, 4> s_{};

  public:
    explicit TestInputs(std::uint64_t seed) {
        for (auto& v : s_) {
            seed += kGoldenGamma;
            v = mix64(seed);
        }
    }

    std::uint64_t operator()() {
        auto& s = s_;
        const auto result = rotl(s[1] * 5U, 7) * 9U;
        const auto t = s[1] << 17;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = rotl(s[3], 45);
        return result;
    }
};

template <class Gen, class Property> void for_all(std::size_t count, Gen gen, Property property) {
    for (std::size_t i = 0; i < count; ++i) {
        const auto input = gen();
        CAPTURE(i, input);
        REQUIRE(property(input));
    }
}
} // namespace terra::test

#define REQUIRE_BITS_EQ(a, b) REQUIRE(::terra::test::same_bits((a), (b)))
