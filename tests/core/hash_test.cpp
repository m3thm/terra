#include "terra/core/bytes.h"
#include "terra/core/hash.h"
#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <vector>

using namespace terra;

TEST_CASE("core/hash/vectors", "[unit]") {
    static_assert(detail::fnv1a64("") == 0xcbf29ce484222325ULL);
    static_assert(detail::fnv1a64("a") == 0xaf63dc4c8601ec8cULL);
    static_assert(hash_string("") == 0xf52a15e9a9b5e89bULL);
    static_assert(hash_string("a") == 0x02c0bdbf481420f8ULL);
    static_assert(hash_string("\xff") == 0x4f2db50f124040cdULL);
    std::uint64_t state = 0;
    for (auto expected : {0xe220a8397b1dcdafULL, 0x6e789e6aa1b965f4ULL, 0x06c45d188009454fULL}) {
        state += kGoldenGamma;
        CHECK(mix64(state) == expected);
    }
    CHECK(hash_cell(42, -3, 5) == 0xdc712ce892415624ULL);
    CHECK(hash_cell(42, -3, 5, 0) == 0x5800bf7768bd24a7ULL);
    CHECK(hash_cell(42, -3, 5, -7) == 0x6ee9135ff4f061d0ULL);
    CHECK(hash_cell(42, -3, 5) != hash_cell(42, 5, -3));
}

TEST_CASE("core/hash/unit_interval", "[unit]") {
    CHECK(u64_to_unit_f64(0) == 0.0);
    CHECK(u64_to_unit_f32(0) == 0.0f);
    CHECK(u64_to_unit_f64(2048) == 0x1p-53);
    CHECK(u64_to_unit_f32(1ULL << 40) == 0x1p-24f);
    CHECK(double_bits(u64_to_unit_f64(UINT64_MAX)) == 0x3fefffffffffffffULL);
    CHECK(float_bits(u64_to_unit_f32(UINT64_MAX)) == 0x3f7fffffU);
}

TEST_CASE("core/hash/content", "[unit]") {
    // xxHash v0.8.3 cli/xsum_sanity_check.c, seed zero
    std::array<std::byte, 2048> data{};
    std::uint64_t gen = 2654435761U;
    for (auto& b : data) {
        b = static_cast<std::byte>(gen >> 56);
        gen *= 11400714785074694797ULL;
    }
    CHECK(to_hex({0, 1}) == "00000000000000000000000000000001");
    CHECK(to_hex(content_hash({})) == "99aa06d3014798d86001c324468d497f");
    const auto s = std::span<const std::byte>{data};
    CHECK(to_hex(content_hash(s.first(1))) == "a6cd5e9392000f6ac44bdff4074eecdb");
    CHECK(to_hex(content_hash(s.first(222))) == "337e09641b948717f1aebd597cec6b3a");
    CHECK(to_hex(content_hash(s)) == "f736557fd47073a5dd59e2c3a5f038e0");
    Hasher128 stream;
    for (auto split : {0U, 1U, 16U, 128U, 240U, 241U, 1024U, 2048U}) {
        stream.reset();
        stream.update(s.first(split));
        CHECK(stream.digest() == content_hash(s.first(split)));
        stream.update({});
        stream.update(s.subspan(split));
        CHECK(stream.digest() == content_hash(s));
    }
}

TEST_CASE("core/hash/avalanche", "[unit]") {
    constexpr unsigned samples = 262144;
    unsigned worst = 0;
    for (unsigned bit = 0; bit < 64; ++bit) {
        std::array<unsigned, 64> count{};
        for (std::uint64_t i = 0; i < samples; ++i) {
            const auto x = (i + 1) * kGoldenGamma;
            auto delta = mix64(x) ^ mix64(x ^ (std::uint64_t{1} << bit));
            while (delta) {
                ++count[static_cast<unsigned>(countr_zero(delta))];
                delta &= delta - 1;
            }
        }
        for (auto n : count)
            worst = std::max(worst, n > samples / 2 ? n - samples / 2 : samples / 2 - n);
    }
    INFO("maximum deviation in samples: " << worst);
    CHECK(worst * 200U <= samples);
}

namespace {
void check_lattice(int side, bool volume) {
    std::array<int, 256> bins{};
    std::vector<std::uint64_t> values;
    std::array<std::int64_t, 3> cross{};
    std::array<int, 3> pairs{};
    const auto label = hash_string("terrain");
    const int half = side / 2;
    const int layers = volume ? side : 1;
    auto centered = [](std::uint64_t h) { return static_cast<int>(h >> 56) * 2 - 255; };
    for (int z = 0; z < layers; ++z) {
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                const auto h = volume ? hash_cell(label, x - half, y - half, z - half)
                                      : hash_cell(label, x - half, y - half);
                ++bins[h & 255U];
                auto neighbor = [&](unsigned axis, int offset) {
                    cross[axis] +=
                        centered(h) *
                        centered(values[values.size() - static_cast<std::size_t>(offset)]);
                    ++pairs[axis];
                };
                if (x)
                    neighbor(0, 1);
                if (y)
                    neighbor(1, side);
                if (z)
                    neighbor(2, side * side);
                values.push_back(h);
            }
        }
    }
    REQUIRE(values.size() == 262144U);
    std::int64_t sum = 0;
    for (auto n : bins)
        sum += static_cast<std::int64_t>(n - 1024) * (n - 1024);
    INFO("chi-square: " << static_cast<double>(sum) / 1024.0);
    CHECK(sum < 360 * 1024);
    // Uniform centered bytes have second moment 21845.
    for (unsigned a = 0; a < (volume ? 3U : 2U); ++a) {
        const auto limit = static_cast<std::int64_t>(pairs[a]) * 21845;
        CHECK(cross[a] * 100 < limit);
        CHECK(cross[a] * 100 > -limit);
    }
    std::sort(values.begin(), values.end());
    CHECK(std::adjacent_find(values.begin(), values.end()) == values.end());
}
} // namespace

TEST_CASE("core/hash/lattice_2d", "[unit]") {
    check_lattice(512, false);
}

TEST_CASE("core/hash/lattice_3d", "[unit]") {
    check_lattice(64, true);
}

TEST_CASE("core/hash/sweep", "[unit][golden]") {
    ByteWriter out(ByteForm::Canonical);
    for (std::uint64_t i = 0; i < 65536; ++i) {
        const auto u = (i + 1) * kGoldenGamma;
        const auto x = static_cast<std::int64_t>(i) - 32768;
        const auto le = to_le(u);
        const auto bytes = std::as_bytes(std::span{&le, 1});
        const auto h = content_hash(bytes);
        out.put_u64(mix64(u));
        out.put_u64(hash_combine(u, i));
        out.put_u64(hash_cell(42, x, -x));
        out.put_u64(hash_cell(42, x, -x, static_cast<std::int64_t>(i)));
        out.put_u64(hash_string({reinterpret_cast<const char*>(&le), sizeof(le)}));
        out.put_u64(u);
        out.put_f64(u64_to_unit_f64(u));
        out.put_f32(u64_to_unit_f32(u));
        out.put_u64(h.hi);
        out.put_u64(h.lo);
    }
    Hasher128 stream;
    auto rest = out.bytes();
    while (!rest.empty()) {
        auto n = std::min<std::size_t>(rest.size(), 997);
        stream.update(rest.first(n));
        rest = rest.subspan(n);
    }
    CHECK(stream.digest() == content_hash(out.bytes()));
    CHECK(to_hex(stream.digest()) == TERRA_HASH_EXPECTED);
}
