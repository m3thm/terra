#pragma once
#include "terra/core/bits.h"
#include "terra/core/error.h"
#include "terra/core/memory.h"
#include <cstring>
#include <functional>
#include <string_view>

namespace terra {
enum class ByteForm { Raw, Canonical };

class ByteWriter {
    std::vector<std::byte, StlAllocator<std::byte>> data_;
    ByteForm form_;

    bool aliases(std::span<const std::byte> input) const noexcept {
        const std::less<const std::byte*> less;
        return !input.empty() && !data_.empty() && !less(input.data(), data_.data()) &&
               less(input.data(), data_.data() + data_.size());
    }

    template <class T> void fixed(T x) {
        const auto le = to_le(x);
        put_bytes(std::as_bytes(std::span{&le, 1}));
    }

  public:
    explicit ByteWriter(ByteForm form = ByteForm::Raw) : form_(form) {}

    std::span<const std::byte> bytes() const & noexcept {
        return data_;
    }
    std::span<const std::byte> bytes() && = delete;
    std::span<const std::byte> bytes() const && = delete;

    void put_bytes(std::span<const std::byte> input) {
        if (input.empty())
            return;
        if (aliases(input)) {
            const auto copy = decltype(data_)(input.begin(), input.end());
            put_bytes(copy);
            return;
        }
        const auto old = data_.size();
        if (input.size() > data_.max_size() - old)
            std::abort();
        data_.resize(old + input.size());
        std::memcpy(data_.data() + old, input.data(), input.size());
    }

    void put_u8(std::uint8_t x) {
        data_.push_back(static_cast<std::byte>(x));
    }

    void put_u16(std::uint16_t x) {
        fixed(x);
    }

    void put_u32(std::uint32_t x) {
        fixed(x);
    }

    void put_u64(std::uint64_t x) {
        fixed(x);
    }

    void put_i64(std::int64_t x) {
        put_u64(bit_cast<std::uint64_t>(x));
    }

    void put_f32(float x) {
        auto u = float_bits(x);
        if (form_ == ByteForm::Canonical && (u & 0x7fffffffU) > 0x7f800000U)
            u = 0x7fc00000U;
        put_u32(u);
    }

    void put_f64(double x) {
        auto u = double_bits(x);
        if (form_ == ByteForm::Canonical && (u & 0x7fffffffffffffffULL) > 0x7ff0000000000000ULL)
            u = double_bits(canonical_nan_f64());
        put_u64(u);
    }

    void put_varint(std::uint64_t x) {
        while (x >= 128) {
            put_u8(static_cast<std::uint8_t>((x & 127U) | 128U));
            x >>= 7;
        }
        put_u8(static_cast<std::uint8_t>(x));
    }

    void put_zigzag(std::int64_t x) {
        const auto u = static_cast<std::uint64_t>(x);
        put_varint((u << 1) ^ (std::uint64_t{0} - (u >> 63)));
    }

    void put_string(std::string_view s) {
        auto view = std::as_bytes(std::span{s.data(), s.size()});
        if (aliases(view)) {
            const auto copy = decltype(data_)(view.begin(), view.end());
            put_varint(copy.size());
            put_bytes(copy);
            return;
        }
        put_varint(s.size());
        put_bytes(view);
    }
};

class ByteReader {
    std::span<const std::byte> rest_;

    template <class T> Result<T> fixed() {
        if (sizeof(T) > rest_.size())
            return Error{ErrorCode::OutOfRange, "truncated scalar"};
        T x;
        std::memcpy(&x, rest_.data(), sizeof(T));
        rest_ = rest_.subspan(sizeof(T));
        return from_le(x);
    }

  public:
    explicit ByteReader(std::span<const std::byte> input) : rest_(input) {}

    std::size_t remaining() const noexcept {
        return rest_.size();
    }

    Result<std::span<const std::byte>> get_bytes(std::size_t n) {
        if (n > remaining())
            return Error{ErrorCode::OutOfRange, "truncated bytes"};
        auto out = rest_.first(n);
        rest_ = rest_.subspan(n);
        return out;
    }

    auto get_u8() {
        return fixed<std::uint8_t>();
    }

    auto get_u16() {
        return fixed<std::uint16_t>();
    }

    auto get_u32() {
        return fixed<std::uint32_t>();
    }

    auto get_u64() {
        return fixed<std::uint64_t>();
    }

    Result<std::int64_t> get_i64() {
        std::uint64_t u;
        TERRA_TRY_ASSIGN(u, get_u64());
        return bit_cast<std::int64_t>(u);
    }

    Result<float> get_f32() {
        std::uint32_t u;
        TERRA_TRY_ASSIGN(u, get_u32());
        return bits_float(u);
    }

    Result<double> get_f64() {
        std::uint64_t u;
        TERRA_TRY_ASSIGN(u, get_u64());
        return bits_double(u);
    }

    Result<std::uint64_t> get_varint() {
        std::uint64_t x = 0;
        for (unsigned i = 0; i < 10; ++i) {
            if (i >= remaining())
                return Error{ErrorCode::OutOfRange, "truncated varint"};
            const auto b = std::to_integer<unsigned>(rest_[i]);
            if (i == 9 && b > 1)
                return Error{ErrorCode::Corrupt, "varint overflow"};
            x |= static_cast<std::uint64_t>(b & 127U) << (7 * i);
            if (b < 128) {
                if (i && b == 0)
                    return Error{ErrorCode::Corrupt, "overlong varint"};
                rest_ = rest_.subspan(i + 1);
                return x;
            }
        }
        return Error{ErrorCode::Corrupt, "invalid varint"};
    }

    Result<std::int64_t> get_zigzag() {
        std::uint64_t u;
        TERRA_TRY_ASSIGN(u, get_varint());
        return bit_cast<std::int64_t>((u >> 1) ^ (std::uint64_t{0} - (u & 1U)));
    }

    Result<std::string_view> get_string() {
        auto cursor = *this;
        std::uint64_t n;
        TERRA_TRY_ASSIGN(n, cursor.get_varint());
        if (n > cursor.remaining())
            return Error{ErrorCode::OutOfRange, "truncated string"};
        auto p = reinterpret_cast<const char*>(cursor.rest_.data());
        rest_ = cursor.rest_.subspan(n);
        return std::string_view{p, n};
    }
};
} // namespace terra
