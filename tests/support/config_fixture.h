#pragma once
#include "terra/config/config.h"
#include "terra/core/bits.h"
#include <array>

namespace terra::test {
inline config::Schema fixture() {
    using namespace config;
    using I = std::int64_t;
    using S = std::string;
    return {
        3,
        {{"demo.active", Kind::Boolean, false, "none", {true}, "Enable demo.", "Shows preview.", 1},
         {"demo.count",
          Kind::Integer,
          false,
          "none",
          {I{2}},
          "Sample count.",
          "Adds dots.",
          2,
          I{1},
          I{8}},
         {"demo.scale", Kind::Real, false, "m", {1.0}, "Dot size.", "Widens dots.", 3, 0.0, 10.0},
         {"label",
          Kind::String,
          false,
          "none",
          {S("a")},
          "A label.",
          "Changes text.",
          1,
          {},
          {},
          {},
          "Use title later."},
         {"mode",
          Kind::Enum,
          false,
          "none",
          {S("a")},
          "Mode.",
          "Changes style.",
          1,
          {},
          {},
          {"a", "b"}},
         {"samples", Kind::Real, true, "none", {}, "Sample list.", "Moves dots.", 1}},
        {{1, [](Editor& e) { return e.rename("demo", "size", "width"); }},
         {2, [](Editor& e) { return e.rename("demo", "width", "scale"); }}}};
}

inline constexpr auto demo_input = R"({"schema_version":1,"demo":{"size":2},"samples":[0.1,-0.0]})";
struct Decimal {
    const char* text;
    std::uint64_t bits;
};

inline constexpr Decimal decimals[] = {
    {"0.1", 0x3fb999999999999aULL},
    {"-0.0", 0x8000000000000000ULL},
    {"1.00000000000000011102230246251565404236316680908203125", 0x3ff0000000000000ULL},
    {"1.00000000000000011102230246251565404236316680908203126", 0x3ff0000000000001ULL},
    {"1.00000000000000033306690738754696212708950042724609375", 0x3ff0000000000002ULL},
    {"9007199254740993", 0x4340000000000000ULL},
    {"9007199254740995", 0x4340000000000002ULL},
    {"2.2250738585072011e-308", 0x000fffffffffffffULL},
    {"2.2250738585072014e-308", 0x0010000000000000ULL},
    {"5e-324", 0x0000000000000001ULL},
    {"2.4703282292062327e-324", 0x0000000000000000ULL},
    {"2.4703282292062328e-324", 0x0000000000000001ULL},
    {"1.7976931348623157e308", 0x7fefffffffffffffULL},
    {"-1e-308", 0x800730d67819e8d2ULL},
    {"3.141592653589793238462643383279502884", 0x400921fb54442d18ULL},
    {"1e23", 0x44b52d02c7e14af6ULL},
};

inline Result<config::ConfigDoc> numbers() {
    std::string input = R"({"schema_version":3,"samples":[)";
    for (const auto& d : decimals) {
        if (input.back() != '[')
            input += ',';
        input += d.text;
    }
    return config::parse(input + "]}", fixture());
}
} // namespace terra::test
