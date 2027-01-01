#include "terra/core/bytes.h"
#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>

using namespace terra;

TEST_CASE("core/bytes/layout", "[unit]") {
    ByteWriter w;
    w.put_u16(0x1234);
    w.put_varint(300);
    w.put_zigzag(-2);
    w.put_string("Z");
    const std::array<unsigned char, 7> expected{0x34, 0x12, 0xac, 0x02, 3, 1, 0x5a};
    CHECK(std::ranges::equal(w.bytes(), std::as_bytes(std::span{expected})));
    w.put_bytes(w.bytes());
    CHECK(w.bytes().size() == 14);
    ByteReader reader(w.bytes());
    auto data = reader.get_bytes(7);
    REQUIRE(data.has_value());
    CHECK(std::ranges::equal(data.value(), std::as_bytes(std::span{expected})));
    ByteWriter strings;
    strings.put_string("abc");
    ByteReader before(strings.bytes());
    strings.put_string(before.get_string().value());
    ByteReader after(strings.bytes());
    CHECK(after.get_string().value() == "abc");
    CHECK(after.get_string().value() == "abc");
}
TEST_CASE("core/bytes/round_trip", "[unit]") {
    ByteWriter w;
    w.put_u8(255);
    w.put_u16(65535);
    w.put_u32(UINT32_MAX);
    w.put_u64(UINT64_MAX);
    w.put_i64(INT64_MIN);
    w.put_f32(bits_float(0xffc01234U));
    w.put_f64(bits_double(0xfff8000000001234ULL));
    w.put_varint(0);
    w.put_varint(UINT64_MAX);
    w.put_zigzag(INT64_MIN);
    w.put_zigzag(INT64_MAX);
    const std::string_view s{"a\0b", 3};
    w.put_string(s);
    w.put_string("");
    ByteReader r(w.bytes());
    CHECK(r.get_u8().value() == 255);
    CHECK(r.get_u16().value() == 65535);
    CHECK(r.get_u32().value() == UINT32_MAX);
    CHECK(r.get_u64().value() == UINT64_MAX);
    CHECK(r.get_i64().value() == INT64_MIN);
    CHECK(float_bits(r.get_f32().value()) == 0xffc01234U);
    CHECK(double_bits(r.get_f64().value()) == 0xfff8000000001234ULL);
    CHECK(r.get_varint().value() == 0);
    CHECK(r.get_varint().value() == UINT64_MAX);
    CHECK(r.get_zigzag().value() == INT64_MIN);
    CHECK(r.get_zigzag().value() == INT64_MAX);
    CHECK(r.get_string().value() == s);
    CHECK(r.get_string().value().empty());
    CHECK(r.remaining() == 0);
}
TEST_CASE("core/bytes/canonical", "[unit]") {
    ByteWriter w(ByteForm::Canonical);
    w.put_f64(bits_double(0xfff8000000000042ULL));
    w.put_f32(bits_float(0x7fc01234U));
    w.put_f64(-0.0);
    w.put_f64(0.0);
    w.put_f32(-0.0f);
    w.put_f32(0.0f);
    ByteReader r(w.bytes());
    CHECK(r.get_u64().value() == 0x7ff8000000000000ULL);
    CHECK(r.get_u32().value() == 0x7fc00000U);
    CHECK(r.get_u64().value() == 0x8000000000000000ULL);
    CHECK(r.get_u64().value() == 0);
    CHECK(r.get_u32().value() == 0x80000000U);
    CHECK(r.get_u32().value() == 0x00000000U);
}
TEST_CASE("core/bytes/malformed", "[unit]") {
    ByteWriter w;
    w.put_string("abcdefghi");
    for (std::size_t n = 0; n < w.bytes().size(); ++n) {
        ByteReader r(w.bytes().first(n));
        CHECK_FALSE(r.get_string().has_value());
        CHECK(r.remaining() == n);
        CHECK_FALSE(r.get_bytes(SIZE_MAX).has_value());
        if (n < 8)
            CHECK_FALSE(r.get_f64().has_value());
    }
    for (const auto& bad : std::vector<std::vector<unsigned char>>{
             {128},
             {128, 0},
             {129, 0},
             {255, 255, 255, 255, 255, 255, 255, 255, 255, 2},
             {128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 0}}) {
        ByteReader r(std::as_bytes(std::span{bad}));
        const auto result = r.get_varint();
        REQUIRE_FALSE(result.has_value());
        CHECK(result.error().code ==
              (bad.size() == 1 ? ErrorCode::OutOfRange : ErrorCode::Corrupt));
        CHECK(r.remaining() == bad.size());
    }
}
