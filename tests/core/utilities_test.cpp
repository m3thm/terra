#include "terra/core/assert.h"
#include "terra/core/bits.h"
#include "terra/core/generator_version.h"
#include "terra/core/memory.h"
#include "terra/core/profile.h"
#include "terra/core/time.h"
#include <catch2/catch_test_macros.hpp>
#include <string_view>

using namespace terra;
namespace {
Result<void> validate(int n) {
    TERRA_CHECK(n >= 0, ErrorCode::InvalidArgument);
    return {};
}
Result<std::unique_ptr<int>> make_number(int n) {
    TERRA_TRY(validate(n));
    return std::make_unique<int>(n);
}
Result<int> unwrap(int n) {
    std::unique_ptr<int> p;
    TERRA_TRY_ASSIGN(p, make_number(n));
    return *p;
}
} // namespace

TEST_CASE("core/bits/wide", "[unit]") {
    static_assert(popcount(7U) == 3 && countl_zero(std::uint32_t{1}) == 31);
    static_assert(countr_zero(8U) == 3 && rotr(rotl(7U, 9), 9) == 7U);
    static_assert(from_le(to_le(42U)) == 42U);
    const auto p = mul_u64_u64(UINT64_MAX, UINT64_MAX);
    CHECK(p.lo == 1);
    CHECK(p.hi == UINT64_MAX - 1);
    CHECK(mul_hi_u64(UINT64_MAX, 2) == 1);
    CHECK(mul_hi_u64(0, UINT64_MAX) == 0);
}
TEST_CASE("core/error/propagate", "[unit]") {
    const auto ok = unwrap(8);
    REQUIRE(ok.has_value());
    CHECK(ok.value() == 8);
    const auto bad = unwrap(-1);
    REQUIRE_FALSE(bad.has_value());
    CHECK(bad.error().code == ErrorCode::InvalidArgument);
    CHECK_FALSE(bad.error().message.empty());
}
TEST_CASE("core/log/filter", "[unit]") {
    struct Record {
        int calls = 0;
        std::string text;
        LogLevel level{};
    } record;
    set_log_callback(
        [](LogLevel l, const char* cat, const char* msg, void* user) {
            auto& r = *static_cast<Record*>(user);
            ++r.calls;
            r.level = l;
            r.text = std::string(cat) + msg;
        },
        &record, LogLevel::Warn);
    int count = 0;
    TERRA_LOG_TRACE("core", "%d", ++count);
    TERRA_LOG_DEBUG("core", "%d", ++count);
    TERRA_LOG_INFO("core", "ignored");
    TERRA_LOG_WARN("core", "%d", 42);
    set_log_callback(nullptr);
    TERRA_LOG_ERROR("core", "silent");
    CHECK(record.calls == 1);
    CHECK(record.text == "core42");
    CHECK(record.level == LogLevel::Warn);
#if defined(NDEBUG)
    CHECK(count == 0);
#else
    CHECK(count == 2);
#endif
}
TEST_CASE("core/memory/buffer_and_arena", "[unit]") {
    static_assert(!std::is_copy_constructible_v<Buffer<int>>);
    Buffer<int> a(10);
    a.span()[0] = 17;
    const auto b = std::move(a);
    CHECK(b.span()[0] == 17);
    CHECK(reinterpret_cast<std::uintptr_t>(b.span().data()) % 64 == 0);
    Buffer<int> empty(0);
    CHECK(empty.span().empty());
    CHECK_FALSE(set_allocator(default_allocator()));
    Arena arena(128);
    auto* first = arena.allocate(1);
    auto* next = arena.allocate(64, 64);
    CHECK(first != next);
    CHECK(reinterpret_cast<std::uintptr_t>(next) % 64 == 0);
    CHECK(arena.try_allocate(1) == nullptr);
    arena.reset();
    CHECK(arena.allocate(1) == first);
    CHECK(arena.try_allocate(SIZE_MAX) == nullptr);
    CHECK(arena.try_allocate(1, 3) == nullptr);
    CHECK(arena.allocate(0) == nullptr);
}
TEST_CASE("core/time/hooks", "[unit]") {
    TERRA_ZONE("utilities");
    Stopwatch watch;
    const auto a = now_ns();
    {
        TERRA_ZONE_N(inner, "sample");
        CHECK(now_ns() >= a);
    }
    watch.reset();
    CHECK(watch.elapsed_ns() >= 0);
    static_assert(kGeneratorVersion == 0);
}
