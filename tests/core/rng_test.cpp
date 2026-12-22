#include "terra/core/rng.h"
#include <catch2/catch_test_macros.hpp>
#include <cmath>

using namespace terra;

TEST_CASE("core/rng/reference", "[unit]") {
    SplitMix64 sm(0);
    for (auto expected : {0xe220a8397b1dcdafULL, 0x6e789e6aa1b965f4ULL, 0x06c45d188009454fULL})
        CHECK(sm.next_u64() == expected);
    Xoshiro256ss x(0);
    for (auto expected : {0x99ec5f36cb75f2b4ULL, 0xbf6e1f784956452aULL, 0x1a5f849d4933e6e0ULL,
                          0x6aa594f1262d2d2cULL})
        CHECK(x.next_u64() == expected);
    CHECK(Xoshiro256ss{0}.next_u32() == 0x99ec5f36U);
    CHECK(SplitMix64{0}.next_u32() == 0xe220a839U);
}

TEST_CASE("core/rng/jumps", "[unit]") {
    Xoshiro256ss a(0), b(0);
    a.jump();
    b.long_jump();
    CHECK(a.next_u64() == 0x376215edc846d62cULL);
    CHECK(a.next_u64() == 0x57c0611de8350ca7ULL);
    CHECK(b.next_u64() == 0xe704a522a72937ebULL);
    CHECK(b.next_u64() == 0x48c8f6cc958e7583ULL);
    a.long_jump();
    b.jump();
    for (unsigned i = 0; i < 16; ++i)
        CHECK(a.next_u64() == b.next_u64());
}

TEST_CASE("core/rng/counter", "[unit]") {
    SplitMix64 rng(42);
    for (unsigned i = 0; i < 4096; ++i)
        REQUIRE(rng.next_u64() == rand_u64(42, i));
    CHECK(rand_u64(42, UINT64_MAX) == mix64(42));
}

TEST_CASE("core/rng/streams", "[unit]") {
    constexpr auto key = derive_key(42, "planner.tectonics", 7);
    static_assert(key == 0x5d674e543b29d0f8ULL);
    CHECK(key != derive_key(42, "planner.tectonics", 8));
    CHECK(key != derive_key(42, "planner.erosion", 7));
    Xoshiro256ss extra(key), a(derive_key(42, "caves")), b(derive_key(42, "caves"));
    for (unsigned i = 0; i < 64; ++i) {
        for (unsigned j = 0; j < i; ++j)
            (void)extra.next_u64();
        CHECK(a.next_u64() == b.next_u64());
    }
}

TEST_CASE("core/rng/exact_counts", "[unit]") {
    for (unsigned b = 1; b < 256; ++b) {
        std::array<unsigned, 256> counts{};
        for (unsigned x = 0; x < 256; ++x) {
            const unsigned p = x * b;
            if (detail::accept_product(static_cast<std::uint8_t>(p), static_cast<std::uint8_t>(b)))
                ++counts[p >> 8];
        }
        for (unsigned i = 0; i < b; ++i) {
            CAPTURE(b, i);
            REQUIRE(counts[i] == 256U / b);
        }
    }
}

TEST_CASE("core/rng/bounds", "[unit]") {
    struct Forced {
        unsigned calls = 0;
        std::uint32_t next_u32() {
            return calls++ == 0 ? 0U : UINT32_MAX;
        }
        std::uint64_t next_u64() {
            return calls++ == 0 ? std::uint64_t{0} : UINT64_MAX;
        }
    };
    Forced a, b;
    CHECK(uniform_u32(a, 3) == 2);
    CHECK(uniform_u64(b, 3) == 2);
    CHECK(a.calls == 2);
    CHECK(b.calls == 2);
    Xoshiro256ss rng(42);
    CHECK(uniform_u32(rng, 1) == 0);
    CHECK(uniform_u64(rng, 1) == 0);
    for (unsigned i = 0; i < 1024; ++i) {
        REQUIRE(uniform_u32(rng, UINT32_MAX) < UINT32_MAX);
        REQUIRE(uniform_u64(rng, UINT64_MAX) < UINT64_MAX);
        REQUIRE(uniform_u64(rng, 0x8000000000000001ULL) < 0x8000000000000001ULL);
    }
}

TEST_CASE("core/rng/floats", "[unit]") {
    Xoshiro256ss a(42), b(42);
    CHECK_FALSE(bernoulli(a, 0.0));
    CHECK(bernoulli(a, 1.0));
    (void)b.next_u64();
    (void)b.next_u64();
    CHECK(a.next_u64() == b.next_u64());
    for (unsigned i = 0; i < 1024; ++i) {
        const auto x = uniform_f32(a);
        const auto y = uniform_f64(a);
        REQUIRE(x >= 0.0f);
        REQUIRE(x < 1.0f);
        REQUIRE(y >= 0.0);
        REQUIRE(y < 1.0);
    }
}

TEST_CASE("core/rng/shuffle", "[unit]") {
    Xoshiro256ss rng(0);
    std::array<int, 8> a{0, 1, 2, 3, 4, 5, 6, 7};
    terra::shuffle(rng, std::span<int>{});
    terra::shuffle(rng, std::span{a}.first<1>());
    terra::shuffle(rng, std::span{a});
    const std::array<int, 8> expected{1, 6, 3, 7, 2, 0, 5, 4};
    CHECK(a == expected);
}

TEST_CASE("core/rng/box_muller", "[unit]") {
    struct TestMath {
        static double log(double x) {
            return std::log(x);
        }
        static double cos(double x) {
            return std::cos(x);
        }
        static double sin(double x) {
            return std::sin(x);
        }
    };
    struct Fixed {
        std::uint64_t first;
        unsigned calls = 0;
        std::uint64_t next_u64() {
            return calls++ == 0 ? first : std::uint64_t{0};
        }
    };
    Fixed half{1ULL << 63};
    const auto p = normal_pair<TestMath>(half);
    CHECK(std::abs(p.first - 1.1774100225154747) < 1e-14);
    CHECK(p.second == 0.0);
    CHECK(half.calls == 2);
    Fixed edge{UINT64_MAX};
    CHECK(std::isfinite(normal_pair<TestMath>(edge).first));
}
