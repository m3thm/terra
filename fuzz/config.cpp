#include "config_fixture.h"
#include <cstdlib>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::string_view input(reinterpret_cast<const char*>(data), size);
    static const auto schema = terra::test::fixture();
    auto a = terra::config::parse(input, schema);
    if (a) {
        auto b = terra::config::parse(a.value().canonical(), schema);
        if (!b || b.value().canonical() != a.value().canonical() ||
            b.value().hash() != a.value().hash())
            std::abort();
    }
    return 0;
}
