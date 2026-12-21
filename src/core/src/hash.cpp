#include "terra/core/hash.h"
#include "terra/core/memory.h"
#define XXH_INLINE_ALL
#include <xxhash.h>

static_assert(XXH_VERSION_NUMBER == 803);
namespace terra {
namespace {
Hash128 convert(XXH128_hash_t value) noexcept {
    return {value.high64, value.low64};
}
} // namespace

Hash128 content_hash(std::span<const std::byte> bytes) noexcept {
    return convert(XXH3_128bits(bytes.data(), bytes.size()));
}

std::string to_hex(Hash128 h) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result(32, '0');
    for (unsigned i = 0; i < 16; ++i) {
        result[15 - i] = digits[(h.hi >> (4 * i)) & 15U];
        result[31 - i] = digits[(h.lo >> (4 * i)) & 15U];
    }
    return result;
}

struct Hasher128::State {
    XXH3_state_t value{};
};

Hasher128::Hasher128() noexcept : state_(StlAllocator<State>{}.allocate(1)) {
    std::construct_at(state_);
    reset();
}

Hasher128::~Hasher128() noexcept {
    std::destroy_at(state_);
    StlAllocator<State>{}.deallocate(state_, 1);
}

void Hasher128::reset() noexcept {
    if (XXH3_128bits_reset(&state_->value) != XXH_OK)
        std::abort();
}

void Hasher128::update(std::span<const std::byte> bytes) noexcept {
    if (!bytes.empty() && XXH3_128bits_update(&state_->value, bytes.data(), bytes.size()) != XXH_OK)
        std::abort();
}

Hash128 Hasher128::digest() const noexcept {
    return convert(XXH3_128bits_digest(&state_->value));
}
} // namespace terra
