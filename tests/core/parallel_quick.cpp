#include "properties.h"
#include "terra/core/fp_env.h"
#include "terra/core/parallel.h"
#include "terra/core/rng.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <optional>
#include <string>

namespace terra::test {
bool parallel_capacity_short() noexcept;
void set_parallel_worker_limit_for_test(int limit) noexcept;
std::string parallel_sweep();
} // namespace terra::test

namespace {
using namespace terra;
using I = std::int64_t;
using U = std::uint64_t;

double sample(U bits) {
    return (static_cast<double>(bits >> 11) * 0x1p-53 - 0.5) *
           ((bits & 1U) ? 0x1p30 : 0x1p-10);
}

std::optional<std::size_t> predicted_blocks(I begin, I end, I grain) {
    if (grain <= 0)
        return std::nullopt;
    if (end <= begin)
        return 0;
    const auto width = static_cast<U>(end) - static_cast<U>(begin);
    const auto count = U{1} + (width - 1) / static_cast<U>(grain);
    if (count > std::numeric_limits<std::size_t>::max())
        return std::nullopt;
    return static_cast<std::size_t>(count);
}

std::optional<std::size_t> checked_mul(std::size_t a, std::size_t b) {
    if (a != 0 && b > std::numeric_limits<std::size_t>::max() / a)
        return std::nullopt;
    return a * b;
}

double reference(const std::array<double, 25>& data, I base, I lo, I hi, I grain) {
    std::array<double, 64> partial{};
    std::size_t n = 0;
    for (I at = lo; at < hi;) {
        const I next = hi - at > grain ? at + grain : hi;
        double sum = 0.0;
        for (I i = at; i < next; ++i)
            sum += data[static_cast<std::size_t>(i - base)];
        partial[n++] = sum;
        at = next;
    }
    while (n > 1) {
        std::size_t dst = 0;
        for (std::size_t i = 0; i < n; i += 2)
            partial[dst++] = i + 1 < n ? partial[i] + partial[i + 1] : partial[i];
        n = dst;
    }
    return n == 0 ? 0.0 : partial[0];
}
} // namespace

TEST_CASE("core/parallel/quick", "[unit][parallel]") {
    const FpEnvGuard guard;
    constexpr I begin = -3;
    constexpr I end = 22;
    constexpr I grain = 4;
    const auto key = derive_key(42, "parallel_quick");
    std::array<double, 25> values{};
    for (std::size_t i = 0; i < values.size(); ++i)
        values[i] = sample(rand_u64(key, i));

    const std::size_t slot_bytes = sizeof(std::optional<double>);
    const auto blocks = predicted_blocks(begin, end, grain);
    REQUIRE(blocks.has_value());
    REQUIRE(*blocks == 7);
    const auto predicted_bytes = checked_mul(*blocks, slot_bytes);
    REQUIRE(predicted_bytes.has_value());
    CAPTURE(slot_bytes, *blocks, *predicted_bytes);
    std::printf("parallel_quick: slot_bytes=%zu blocks=%zu predicted_bytes=%zu\n",
                slot_bytes, *blocks, *predicted_bytes);

    auto run = [&](Executor& ex, int requested, int actual) {
        auto check_range = [&](I lo, I hi) {
            const double expected = reference(values, begin, lo, hi, grain);
            const double got = parallel_reduce(
                ex, lo, hi, grain, 0.0,
                [&](I block_lo, I block_hi) {
                    double sum = 0.0;
                    for (I i = block_lo; i < block_hi; ++i)
                        sum += values[static_cast<std::size_t>(i - begin)];
                    return sum;
                },
                [](double a, double b) { return a + b; });
            CAPTURE(requested, actual, lo, hi);
            REQUIRE(test::same_bits(got, expected));
        };

        check_range(begin, end); // non-power-of-two block count, one-element tail
        check_range(I{0}, I{7}); // tail block of three values

        int calls = 0;
        const auto empty = parallel_reduce(
            ex, I{5}, I{5}, grain, 42.0,
            [&](I, I) {
                ++calls;
                return 1.0;
            },
            [](double a, double b) { return a + b; });
        CHECK(empty == 42.0);
        const auto reversed = parallel_reduce(
            ex, I{5}, I{2}, grain, 42.0,
            [&](I, I) {
                ++calls;
                return 1.0;
            },
            [](double a, double b) { return a + b; });
        CHECK(reversed == 42.0);
        CHECK(calls == 0);
        std::printf("parallel_quick: requested=%d actual=%d matched\n", requested, actual);
    };

    InlineExecutor inline_executor;
    run(inline_executor, 1, inline_executor.concurrency());
    ThreadPool zero(0);
    run(zero, 0, zero.worker_count());
    for (int requested : {2, 5}) {
        ThreadPool pool(requested);
        run(pool, requested, pool.worker_count());
    }
}

TEST_CASE("core/parallel/short_capacity", "[unit][parallel]") {
    terra::test::set_parallel_worker_limit_for_test(1);
    const std::string line = terra::test::parallel_sweep();
    const bool unavailable = terra::test::parallel_capacity_short();
    terra::test::set_parallel_worker_limit_for_test(-1);
    CHECK(line.empty());
    CHECK(unavailable);
}
