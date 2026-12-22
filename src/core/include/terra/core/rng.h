#pragma once
#include "terra/core/bits.h"
#include "terra/core/hash.h"
#include <array>
#include <cmath>
#include <cstdlib>
#include <span>
#include <utility>

namespace terra {
class SplitMix64 {
    std::uint64_t state_;

  public:
    explicit constexpr SplitMix64(std::uint64_t seed) noexcept : state_(seed) {}
    constexpr std::uint64_t next_u64() noexcept {
        state_ += kGoldenGamma;
        return mix64(state_);
    }
    constexpr std::uint32_t next_u32() noexcept {
        return static_cast<std::uint32_t>(next_u64() >> 32);
    }
};

constexpr std::uint64_t rand_u64(std::uint64_t key, std::uint64_t counter) noexcept {
    return mix64(key + (counter + 1) * kGoldenGamma);
}

constexpr std::uint64_t derive_key(std::uint64_t parent, std::string_view label,
                                   std::uint64_t index = 0) noexcept {
    return hash_combine(hash_combine(mix64(parent), hash_string(label)), index);
}

// xoshiro256** 1.0 and fixed jump constants, Blackman and Vigna (2018).
// https://prng.di.unimi.it/xoshiro256starstar.c
class Xoshiro256ss {
    using State = std::array<std::uint64_t, 4>;
    State s_{};
    constexpr void advance(const State& polynomial) noexcept {
        State result{};
        for (auto word : polynomial) {
            for (unsigned bit = 0; bit < 64; ++bit) {
                if ((word >> bit) & 1U) {
                    for (std::size_t i = 0; i < 4; ++i)
                        result[i] ^= s_[i];
                }
                (void)next_u64();
            }
        }
        s_ = result;
    }

  public:
    explicit constexpr Xoshiro256ss(std::uint64_t seed) noexcept {
        SplitMix64 seeder(seed);
        for (auto& v : s_)
            v = seeder.next_u64();
    }
    constexpr std::uint64_t next_u64() noexcept {
        const auto result = rotl(s_[1] * 5U, 7) * 9U;
        const auto t = s_[1] << 17;
        s_[2] ^= s_[0];
        s_[3] ^= s_[1];
        s_[1] ^= s_[2];
        s_[0] ^= s_[3];
        s_[2] ^= t;
        s_[3] = rotl(s_[3], 45);
        return result;
    }
    constexpr std::uint32_t next_u32() noexcept {
        return static_cast<std::uint32_t>(next_u64() >> 32);
    }
    constexpr std::uint64_t operator()() noexcept {
        return next_u64();
    }
    constexpr void jump() noexcept {
        advance({0x180ec6d33cfd0abaULL, 0xd5a61266f0c9392cULL, 0xa9582618e03fc9aaULL,
                 0x39abdc4529b1661cULL});
    }
    constexpr void long_jump() noexcept {
        advance({0x76e15d3efefdcbbfULL, 0xc5004e441c522fb3ULL, 0x77710069854ee241ULL,
                 0x39109bb02acbe635ULL});
    }
};

namespace detail {
template <class U> constexpr bool accept_product(U low, U bound) noexcept {
    if (low >= bound)
        return true;
    const auto wrapped = static_cast<U>(U{0} - bound);
    return low >= wrapped % bound;
}
} // namespace detail

template <class R> std::uint32_t uniform_u32(R& rng, std::uint32_t bound) noexcept {
    if (!bound)
        std::abort();
    for (;;) {
        const auto product = static_cast<std::uint64_t>(rng.next_u32()) * bound;
        if (detail::accept_product(static_cast<std::uint32_t>(product), bound))
            return static_cast<std::uint32_t>(product >> 32);
    }
}

template <class R> std::uint64_t uniform_u64(R& rng, std::uint64_t bound) noexcept {
    if (!bound)
        std::abort();
    for (;;) {
        const auto p = mul_u64_u64(rng.next_u64(), bound);
        if (detail::accept_product(p.lo, bound))
            return p.hi;
    }
}

template <class R> constexpr double uniform_f64(R& rng) noexcept {
    return u64_to_unit_f64(rng.next_u64());
}

template <class R> constexpr float uniform_f32(R& rng) noexcept {
    return u64_to_unit_f32(rng.next_u64());
}

template <class R> constexpr bool bernoulli(R& rng, double p) noexcept {
    if (!(p >= 0.0 && p <= 1.0))
        std::abort();
    return uniform_f64(rng) < p;
}

template <class R, class T, std::size_t N> void shuffle(R& rng, std::span<T, N> items) {
    for (auto n = items.size(); n > 1; --n) {
        const auto j = uniform_u64(rng, n);
        std::swap(items[n - 1], items[j]);
    }
}

// F6 provides the deterministic transcendental operations.
template <class Math, class R> std::pair<double, double> normal_pair(R& rng) {
    const double u = 1.0 - uniform_f64(rng);
    const double angle = 0x1.921fb54442d18p+2 * uniform_f64(rng);
    const double radius = std::sqrt(-2.0 * Math::log(u));
    return {radius * Math::cos(angle), radius * Math::sin(angle)};
}
} // namespace terra
