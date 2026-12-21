#include "golden.h"
#include "properties.h"

using namespace terra;
using namespace terra::test;

TEST_CASE("support/float/spacing", "[unit]") {
    REQUIRE_BITS_EQ(1.0, bits_double(0x3ff0000000000000ULL));
    CHECK_FALSE(same_bits(-0.0, 0.0));
    CHECK(ulp_distance(-0.0, 0.0) == 0);
    CHECK(ulp_distance(1.0, 0x1.0000000000001p0) == 1);
    CHECK(ulp_distance(-1.0f, -0x1.000002p0f) == 1);
    CHECK(ulp_distance(-bits_float(1), bits_float(1)) == 2);
    CHECK(ulp_distance(canonical_nan_f64(), 0.0) == UINT64_MAX);
    CHECK(ulp_distance(std::numeric_limits<double>::infinity(), 1.0) == UINT64_MAX);
}
TEST_CASE("support/property/repeat", "[unit]") {
    TestInputs a(0), b(0);
    CHECK(a() == 0x99ec5f36cb75f2b4ULL);
    (void)b();
    for_all(1024, a, [&](std::uint64_t x) { return x == b(); });
}
TEST_CASE("support/property/zigzag", "[unit]") {
    for_all(4096, TestInputs{42}, [](std::uint64_t u) {
        const auto x = bit_cast<std::int64_t>(u);
        ByteWriter w;
        w.put_zigzag(x);
        ByteReader r(w.bytes());
        const auto result = r.get_zigzag();
        return result && result.value() == x && r.remaining() == 0;
    });
}
TEST_CASE("support/golden/canonical", "[unit]") {
    GoldenRecorder g("test.values");
    ByteWriter w(ByteForm::Canonical);
    for (std::uint64_t i = 0; i < 600; ++i) {
        g.add_f64(bits_double(0xfff8000000000001ULL));
        w.put_f64(canonical_nan_f64());
        g.add_u64(i);
        w.put_u64(i);
    }
    g.add_f32(-0.0f);
    w.put_f32(-0.0f);
    CHECK(g.digest() == content_hash(w.bytes()));
    CHECK(g.finish("sample") == "test.values  " + to_hex(content_hash(w.bytes())) + "  # sample\n");
}
