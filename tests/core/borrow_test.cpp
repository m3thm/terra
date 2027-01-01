#include "terra/core/bytes.h"
#include "terra/core/error.h"
#include "terra/core/memory.h"
#include <catch2/catch_test_macros.hpp>
#include <concepts>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

using namespace terra;

namespace {
template <class T>
concept MutableLvalueSpan = requires(T& value) {
    { value.span() } -> std::same_as<std::span<int>>;
    value.span()[0] = 1;
};

template <class T>
concept ConstLvalueSpan = requires(const T& value) {
    { value.span() } -> std::same_as<std::span<const int>>;
};

template <class T>
concept RvalueSpan = requires(T&& value) {
    std::move(value).span();
};

template <class T>
concept ConstRvalueSpan = requires(const T&& value) {
    std::move(value).span();
};

template <class T>
concept ReadOnlyBytes = requires(T& value) {
    { value.bytes() } -> std::same_as<std::span<const std::byte>>;
};

template <class T>
concept ConstReadOnlyBytes = requires(const T& value) {
    { value.bytes() } -> std::same_as<std::span<const std::byte>>;
};

template <class T>
concept MutableBytes = requires(T& value) {
    value.bytes()[0] = std::byte{1};
};

template <class T>
concept RvalueBytes = requires(T&& value) {
    std::move(value).bytes();
};

template <class T>
concept ConstRvalueBytes = requires(const T&& value) {
    std::move(value).bytes();
};

template <class T>
concept LvalueValue = requires(Result<T>& value) {
    { value.value() } -> std::same_as<T&>;
};

template <class T>
concept ConstLvalueValue = requires(const Result<T>& value) {
    { value.value() } -> std::same_as<const T&>;
};

template <class T>
concept RvalueValue = requires(Result<T>&& value) {
    { std::move(value).value() } -> std::same_as<T>;
};

template <class T>
concept ConstRvalueValue = requires(const Result<T>&& value) {
    std::move(value).value();
};

template <class R>
concept LvalueError = requires(R& value) {
    { value.error() } -> std::same_as<const Error&>;
};

template <class R>
concept RvalueError = requires(R&& value) {
    std::move(value).error();
};

template <class R>
concept ConstRvalueError = requires(const R&& value) {
    std::move(value).error();
};

struct MoveOnly {
    int value = 0;
    explicit MoveOnly(int v) : value(v) {}
    MoveOnly(const MoveOnly&) = delete;
    MoveOnly& operator=(const MoveOnly&) = delete;
    MoveOnly(MoveOnly&&) noexcept = default;
    MoveOnly& operator=(MoveOnly&&) noexcept = default;
};

struct ThrowingMove {
    ThrowingMove() = default;
    ThrowingMove(ThrowingMove&&) noexcept(false) {}
    ThrowingMove& operator=(ThrowingMove&&) noexcept(false) {
        return *this;
    }
};

struct Immovable {
    Immovable() = default;
    Immovable(const Immovable&) = delete;
    Immovable(Immovable&&) = delete;
};

static_assert(MutableLvalueSpan<Buffer<int>>);
static_assert(ConstLvalueSpan<Buffer<int>>);
static_assert(!RvalueSpan<Buffer<int>>);
static_assert(!ConstRvalueSpan<Buffer<int>>);

static_assert(ReadOnlyBytes<ByteWriter>);
static_assert(ConstReadOnlyBytes<ByteWriter>);
static_assert(!MutableBytes<ByteWriter>);
static_assert(!RvalueBytes<ByteWriter>);
static_assert(!ConstRvalueBytes<ByteWriter>);

static_assert(LvalueValue<int>);
static_assert(ConstLvalueValue<int>);
static_assert(RvalueValue<int>);
static_assert(RvalueValue<MoveOnly>);
static_assert(!RvalueValue<Immovable>);
static_assert(ConstLvalueValue<MoveOnly>);
static_assert(!ConstRvalueValue<int>);
static_assert(!ConstRvalueValue<MoveOnly>);

static_assert(LvalueError<Result<int>>);
static_assert(LvalueError<Result<void>>);
static_assert(!RvalueError<Result<int>>);
static_assert(!ConstRvalueError<Result<int>>);
static_assert(!RvalueError<Result<void>>);
static_assert(!ConstRvalueError<Result<void>>);

static_assert(noexcept(std::declval<Result<MoveOnly>&&>().value()));
static_assert(noexcept(std::declval<Result<int>&&>().value()));
static_assert(!noexcept(std::declval<Result<ThrowingMove>&&>().value()));
} // namespace

TEST_CASE("core/borrow/lvalue_views", "[unit]") {
    Buffer<int> buffer(4);
    buffer.span()[0] = 17;
    CHECK(buffer.span()[0] == 17);
    const auto& const_buffer = buffer;
    CHECK(const_buffer.span()[0] == 17);

    ByteWriter writer;
    writer.put_u8(0x2a);
    CHECK(writer.bytes().size() == 1);
    CHECK(writer.bytes()[0] == std::byte{0x2a});
    const auto& const_writer = writer;
    CHECK(const_writer.bytes()[0] == std::byte{0x2a});
}

TEST_CASE("core/borrow/result_move", "[unit]") {
    Result<int> lvalue = 7;
    lvalue.value() = 8;
    CHECK(lvalue.value() == 8);
    const auto& const_lvalue = lvalue;
    CHECK(const_lvalue.value() == 8);
    CHECK(std::move(Result<int>{9}).value() == 9);

    Result<std::unique_ptr<int>> owned = std::make_unique<int>(42);
    REQUIRE(owned.has_value());
    auto extracted = std::move(owned).value();
    REQUIRE(extracted != nullptr);
    CHECK(*extracted == 42);

    Result<MoveOnly> move_only{MoveOnly{5}};
    auto moved = std::move(move_only).value();
    CHECK(moved.value == 5);

    Result<MoveOnly> failed{Error{ErrorCode::InvalidArgument, "bad"}};
    CHECK(failed.error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("core/borrow/string_view", "[unit]") {
    std::string text = "borrowed";
    Result<std::string_view> view_result{std::string_view{text}};
    const auto view = std::move(view_result).value();
    CHECK(view.data() == text.data());
    CHECK(view == "borrowed");

    ByteWriter writer;
    writer.put_string(text);
    ByteReader reader(writer.bytes());
    const auto borrowed = reader.get_string().value();
    CHECK(borrowed == "borrowed");
    CHECK(borrowed.data() == reinterpret_cast<const char*>(writer.bytes().data() + 1));
}
