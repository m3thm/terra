#pragma once
#include "terra/core/error.h"
#include "terra/core/hash.h"
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace terra::config {
enum class Kind { Boolean, Integer, Real, String, Enum };
using Scalar = std::variant<bool, std::int64_t, double, std::string>;
using Values = std::vector<Scalar>;

struct Param {
    std::string path;
    Kind kind;
    bool array;
    std::string unit;
    Values defaults;
    std::string doc;
    std::string effect;
    int since;
    std::optional<Scalar> minimum{}, maximum{};
    std::vector<std::string> choices{};
    std::string deprecated{};
};

// A migration receives a source-aware editor. Each step advances one version.
struct Editor {
    virtual ~Editor() = default;
    virtual Result<void> rename(std::string_view group, std::string_view from,
                                std::string_view to) = 0;
};

using Migration = Result<void> (*)(Editor&);
struct Schema {
    int version = 1;
    std::vector<Param> params{};
    std::map<int, Migration> steps{};
};

class ConfigDoc {
    friend Result<ConfigDoc> parse(std::string_view, const Schema&) noexcept;
    ConfigDoc() = default;
    int original_ = 0;
    std::string canonical_;
    std::map<std::string, Values, std::less<>> values_;

  public:
    int original_version() const noexcept {
        return original_;
    }
    const std::string& canonical() const noexcept {
        return canonical_;
    }
    Hash128 hash() const noexcept {
        return content_hash(std::as_bytes(std::span(canonical_.data(), canonical_.size())));
    }
    // Scalars have one element. An empty array still has a registry entry.
    const Values* find(std::string_view path) const noexcept {
        const auto it = values_.find(path);
        return it == values_.end() ? nullptr : &it->second;
    }
};

Result<ConfigDoc> parse(std::string_view text, const Schema& schema = {}) noexcept;
Result<std::string> describe_schema_markdown(const Schema& schema = {}) noexcept;
Result<std::string> export_json_schema(const Schema& schema = {}) noexcept;
} // namespace terra::config
