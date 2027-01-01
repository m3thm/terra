#pragma once
#include "terra/core/platform.h"
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

namespace terra {
inline constexpr std::uint64_t kGoldenGamma = 0x9e3779b97f4a7c15ULL;

constexpr std::uint64_t mix64(std::uint64_t z) noexcept {
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

constexpr std::uint64_t hash_combine(std::uint64_t h, std::uint64_t v) noexcept {
    return mix64((h ^ v) + kGoldenGamma);
}

constexpr std::uint64_t hash_cell(std::uint64_t key, std::int64_t x, std::int64_t y) noexcept {
    const auto h = hash_combine(mix64(key), static_cast<std::uint64_t>(x));
    return hash_combine(h, static_cast<std::uint64_t>(y));
}

constexpr std::uint64_t hash_cell(std::uint64_t key, std::int64_t x, std::int64_t y,
                                  std::int64_t z) noexcept {
    return hash_combine(hash_cell(key, x, y), static_cast<std::uint64_t>(z));
}

namespace detail {
constexpr std::uint64_t fnv1a64(std::string_view text) noexcept {
    std::uint64_t h = 0xcbf29ce484222325ULL;
    for (char c : text) {
        h ^= static_cast<unsigned char>(c);
        h *= 0x100000001b3ULL;
    }
    return h;
}
} // namespace detail

constexpr std::uint64_t hash_string(std::string_view text) noexcept {
    return mix64(detail::fnv1a64(text));
}

constexpr double u64_to_unit_f64(std::uint64_t u) noexcept {
    return static_cast<double>(u >> 11) * 0x1p-53;
}

constexpr float u64_to_unit_f32(std::uint64_t u) noexcept {
    return static_cast<float>(u >> 40) * 0x1p-24f;
}

struct Hash128 {
    std::uint64_t hi, lo;
    bool operator==(const Hash128&) const = default;
};

Hash128 content_hash(std::span<const std::byte> bytes) noexcept;
std::string to_hex(Hash128 h);

class Hasher128 {
    struct State;
    State* state_;

  public:
    Hasher128() noexcept;
    ~Hasher128() noexcept;
    Hasher128(const Hasher128&) = delete;
    Hasher128& operator=(const Hasher128&) = delete;
    void reset() noexcept;
    void update(std::span<const std::byte> bytes) noexcept;
    Hash128 digest() const noexcept;
};
} // namespace terra
