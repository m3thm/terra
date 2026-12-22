#include "config_fixture.h"
#include "golden.h"

namespace terra::test {
std::string decimal_sweep() {
    auto parsed = numbers();
    if (!parsed)
        return {};
    const auto* a = parsed.value().find("samples");
    if (!a || a->size() != std::size(decimals))
        return {};
    GoldenRecorder g("config.decimals");
    for (const auto& x : *a)
        g.add_u64(double_bits(std::get<double>(x)));
    return g.finish("16 raw binary64 words in corpus order");
}
std::string config_sweep() {
    auto parsed = config::parse(demo_input, fixture());
    if (!parsed)
        return {};
    return "config.canonical  " + to_hex(parsed.value().hash()) +
           "  # migrated fixture v3 with defaults\n";
}
} // namespace terra::test
