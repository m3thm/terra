#include "config_fixture.h"
#include <catch2/catch_test_macros.hpp>
#include <limits>

namespace {
using namespace terra;
using namespace terra::config;
using namespace terra::test;

std::string failure(std::string_view text) {
    auto result = parse(text, fixture());
    REQUIRE_FALSE(result.has_value());
    REQUIRE(result.error().code == ErrorCode::Parse);
    return result.error().message;
}

TEST_CASE("config/minimal", "[unit][config]") {
    auto a = parse("/* config */ {\r\n\"schema_version\":1 // current\r\n}");
    REQUIRE(a.has_value());
    REQUIRE(a.value().canonical() == R"({"schema_version":1})");
    REQUIRE(a.value().original_version() == 1);
    REQUIRE_FALSE(a.value().find("demo.active"));
    REQUIRE_FALSE(parse(demo_input).has_value());
    REQUIRE_FALSE(parse(R"({"schema_version":2})").has_value());
    auto b = parse(R"({"schema_version":3})", fixture());
    REQUIRE(b.has_value());
    REQUIRE(
        b.value().canonical() ==
        R"({"demo":{"active":true,"count":2,"scale":1.0},"label":"a","mode":"a","samples":[],"schema_version":3})");
    const auto* samples = b.value().find("samples");
    REQUIRE(samples);
    REQUIRE(samples->empty());
}

TEST_CASE("config/migrations", "[unit][config]") {
    auto a = parse(demo_input, fixture());
    auto b = parse(R"({"samples":[0.10,-0.0],"demo":{"width":2.0},"schema_version":2})", fixture());
    auto c = parse(R"({"samples":[1e-1,-0.0],"demo":{"scale":2,"active":true},"schema_version":3})",
                   fixture());
    REQUIRE(a.has_value());
    REQUIRE(b.has_value());
    REQUIRE(c.has_value());
    REQUIRE(a.value().original_version() == 1);
    REQUIRE(b.value().original_version() == 2);
    REQUIRE(c.value().original_version() == 3);
    REQUIRE(
        a.value().canonical() ==
        R"({"demo":{"active":true,"count":2,"scale":2.0},"label":"a","mode":"a","samples":[0.1,-0.0],"schema_version":3})");
    REQUIRE(b.value().canonical() == a.value().canonical());
    REQUIRE(a.value().hash() == c.value().hash());
    const auto* scale = a.value().find("demo.scale");
    REQUIRE(scale);
    REQUIRE(std::get<double>(scale->at(0)) == 2.0);
    REQUIRE(failure(R"({"schema_version":1,"demo":{"size":20}})") ==
            "1:36 demo.scale above maximum 10.0\n");
    REQUIRE(failure(R"({"schema_version":1,"demo":{"size":1,"width":2}})") ==
            "1:29 demo.size migration conflicts with demo.width\n");
}

TEST_CASE("config/problems", "[unit][config]") {
    const auto errors = failure("{\n"
                                " \"schema_version\":3,\n"
                                " /* hi */ \"demo\":{\"acive\":0,\"count\":1.5,\"scale\":-1},\n"
                                " \"samples\":[false, \"x\"], \"mode\":\"c\", \"label\":null\n"
                                "}");
    REQUIRE(errors == "3:19 demo.acive unknown key, did you mean active?\n"
                      "3:37 demo.count expected integer\n"
                      "3:49 demo.scale below minimum 0.0\n"
                      "4:46 label expected string\n"
                      "4:33 mode expected one of [\"a\",\"b\"]\n"
                      "4:13 samples[0] expected number\n"
                      "4:20 samples[1] expected number\n");
    REQUIRE(failure(R"({"schema_version":3,"demo":1})").starts_with("1:28 demo expected object"));
    REQUIRE(
        failure(R"({"schema_version":3,"samples":1})").starts_with("1:31 samples expected array"));
    REQUIRE(failure(R"({"schema_version":3,"demo":{"active":0}})")
                .starts_with("1:38 demo.active expected boolean"));
    REQUIRE(failure(R"({"schema_version":3,"demo":{"count":2.0}})")
                .starts_with("1:37 demo.count expected integer"));
    REQUIRE(failure(R"({"schema_version":3,"demo":{"count":9223372036854775808}})")
                .starts_with("1:37 demo.count expected integer"));
    REQUIRE(failure(R"({"schema_version":3,"demo.count":2})")
                .starts_with("1:21 [\"demo.count\"] unknown key"));
    REQUIRE(failure("{\r\n// note\r\n\"schema_versin\":1}")
                .find("3:1 schema_versin unknown key, did you mean schema_version?") !=
            std::string::npos);
}
TEST_CASE("config/syntax", "[unit][config]") {
    REQUIRE(failure(" []").starts_with("1:2 $ expected object"));
    REQUIRE(failure("{}") == "1:1 schema_version required\n");
    for (const auto* s : {"0", "4", "false", "1.0", "null", "-1"})
        REQUIRE(failure(std::string("{\"schema_version\":") + s + "}")
                    .starts_with("1:19 schema_version expected supported"));
    REQUIRE(failure(R"({"schema_version":3,})").starts_with("1:21 $ invalid JSON"));
    REQUIRE(failure(R"({"schema_version":3,"samples":[1e999]})")
                .starts_with("1:36 samples[0] invalid JSON"));
    REQUIRE(failure(R"({"schema_version":3,"schema_\u0076ersion":3})") ==
            "1:21 schema_version duplicate key\n");
    REQUIRE(failure(std::string("{}") + char{0}).starts_with("1:3 $ raw NUL"));
    REQUIRE(failure(std::string(1048577, ' ')).starts_with("1:1 $ input exceeds"));
    REQUIRE(failure(std::string(33, '[') + std::string(33, ']')).find("document limit exceeded") !=
            std::string::npos);
    REQUIRE(failure("{\"" + std::string(129, 'x') + "\":1}").starts_with("1:2 $ key exceeds"));
    REQUIRE_FALSE(parse(R"({"schema_version":1} /*)").has_value());
}
TEST_CASE("config/registry", "[unit][config]") {
    auto schema = fixture();
    schema.steps.erase(1);
    REQUIRE_FALSE(export_json_schema(schema).has_value());
    schema = fixture();
    schema.params[1].defaults = {std::int64_t{9}};
    REQUIRE_FALSE(describe_schema_markdown(schema).has_value());
    schema = fixture();
    schema.params.back().path = "demo";
    REQUIRE_FALSE(parse(demo_input, schema).has_value());
    schema = fixture();
    schema.params.back().path = "label";
    REQUIRE_FALSE(parse(demo_input, schema).has_value());
    schema = fixture();
    schema.params[4].array = true;
    schema.params[4].defaults = {std::string("b")};
    REQUIRE(failure(R"({"schema_version":3,"mode":"z"})").starts_with("1:28 mode expected one of"));
    auto a = parse(R"({"schema_version":3,"mode":["a","b"]})", schema);
    REQUIRE(a.has_value());
    const auto* modes = a.value().find("mode");
    REQUIRE(modes);
    REQUIRE(modes->size() == 2);
    REQUIRE_FALSE(parse(R"({"schema_version":3,"mode":["x"]})", schema).has_value());
}

TEST_CASE("config/decimal-bits", "[unit][config]") {
    auto a = numbers();
    REQUIRE(a.has_value());
    const auto* samples = a.value().find("samples");
    REQUIRE(samples);
    REQUIRE(samples->size() == std::size(decimals));
    for (std::size_t i = 0; i < samples->size(); ++i) {
        CAPTURE(i, decimals[i].text);
        REQUIRE(double_bits(std::get<double>(samples->at(i))) == decimals[i].bits);
    }
    auto again = parse(a.value().canonical(), fixture());
    REQUIRE(again.has_value());
    REQUIRE(again.value().hash() == a.value().hash());
    REQUIRE(again.value().canonical() == a.value().canonical());
}
TEST_CASE("config/description", "[unit][config]") {
    auto md = describe_schema_markdown(fixture());
    REQUIRE(md.has_value());
    REQUIRE(
        md.value() ==
        "# Terra schema 3\n"
        "\n"
        "Required integer `schema_version` = 3.\n"
        "\n"
        "| Path | Type | Unit | Default | Range | Description | Effect | Since | Deprecated |\n"
        "| --- | --- | --- | --- | --- | --- | --- | --- | --- |\n"
        "| `demo.active` | boolean | none | true | - | Enable demo. | Shows preview. | 1 | - |\n"
        "| `demo.count` | integer | none | 2 | 1 .. 8 | Sample count. | Adds dots. | 2 | - |\n"
        "| `demo.scale` | number | m | 1.0 | 0.0 .. 10.0 | Dot size. | Widens dots. | 3 | - |\n"
        "| `label` | string | none | \"a\" | - | A label. | Changes text. | 1 | Use title later. "
        "|\n"
        "| `mode` | enum | none | \"a\" | \\[\"a\",\"b\"\\] | Mode. | Changes style. | 1 | - |\n"
        "| `samples` | number[] | none | \\[\\] | - | Sample list. | Moves dots. | 1 | - |\n");
    auto json = export_json_schema(fixture());
    REQUIRE(json.has_value());
    for (const auto* marker :
         {R"("additionalProperties": false)", R"("const": 3)", R"("items": {)",
          R"("deprecated": true)", R"("maximum": 10.0)", R"("enum": [)", R"("required": [)"})
        REQUIRE(json.value().find(marker) != std::string::npos);
}
} // namespace
