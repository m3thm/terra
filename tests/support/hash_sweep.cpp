#include "golden.h"
#include <algorithm>
namespace terra::test {
std::string hash_sweep() {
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

    GoldenRecorder g("hash.sweep");
    auto rest = out.bytes();

    while (!rest.empty()) {
        const auto n = std::min<std::size_t>(rest.size(), 997);
        g.add_bytes(rest.first(n));
        rest = rest.subspan(n);
    }

    if (g.digest() != content_hash(out.bytes()))
        return {};
    return g.finish("65536 canonical F3 records");
}
} // namespace terra::test
