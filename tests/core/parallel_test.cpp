#include "properties.h"
#include "worker_capacity.h"
#include "terra/core/parallel.h"
#include <array>
#include <chrono>
#include <semaphore>
#include <string>

namespace {
using namespace terra;
using I = std::int64_t;
using U = std::uint64_t;

TEST_CASE("core/parallel/ranges", "[unit][parallel]") {
    InlineExecutor ex;
    std::vector<std::pair<I, I>> ranges;
    auto collect = [&](I lo, I hi) { ranges.emplace_back(lo, hi); };
    parallel_for(ex, 0, 0, 1, collect);
    parallel_for(ex, 7, -1, 2, collect);
    REQUIRE(ranges.empty());
    parallel_for(ex, -5, 4, 4, collect);
    const std::vector<std::pair<I, I>> expected{{-5, -1}, {-1, 3}, {3, 4}};
    REQUIRE(ranges == expected);
    ranges.clear();
    parallel_for(ex, INT64_MIN, INT64_MAX, INT64_MAX, collect);
    const std::vector<std::pair<I, I>> wide{
        {INT64_MIN, -1}, {-1, INT64_MAX - 1}, {INT64_MAX - 1, INT64_MAX}};
    REQUIRE(ranges == wide);
    int calls = 0;
    const auto result = parallel_reduce(
        ex, 3, 3, 1, 42,
        [&](I, I) {
            ++calls;
            return 1;
        },
        [](int a, int b) { return a + b; });
    REQUIRE(result == 42);
    REQUIRE(calls == 0);
}

TEST_CASE("core/parallel/tree", "[unit][parallel]") {
    ThreadPool pool(2);
    const auto tree = parallel_reduce(
        pool, 0, 5, 1, std::string{}, [](I i, I) { return std::to_string(i); },
        [](const std::string& a, const std::string& b) { return "(" + a + "," + b + ")"; });
    REQUIRE(tree == "(((0,1),(2,3)),4)");
    const std::array<double, 4> a{0x1p60, 1.0, -0x1p60, 1.0};
    const auto sum = parallel_reduce(
        pool, 0, 4, 1, 0.0, [&](I i, I) { return a[static_cast<std::size_t>(i)]; },
        [](double x, double y) { return x + y; });
    REQUIRE_BITS_EQ(sum, 0.0);
}

struct Gate {
    std::binary_semaphore entered{0}, release{0};
    static void block(void* raw) {
        auto& g = *static_cast<Gate*>(raw);
        g.entered.release();
        g.release.acquire();
    }
};

TEST_CASE("core/parallel/priority", "[unit][extended][parallel]") {
    Gate gate;
    std::vector<int> order;
    struct Item {
        std::vector<int>* log;
        int id;
    };
    std::array<Item, 5> items{};
    {
        ThreadPool pool(1);
        TERRA_REQUIRE_WORKERS(pool, 1);
        pool.submit(Gate::block, &gate);
        gate.entered.acquire();
        constexpr std::array<int, 5> priorities{0, 7, -3, 7, 1};
        for (std::size_t i = 0; i < items.size(); ++i) {
            items[i] = {&order, static_cast<int>(i)};
            pool.submit(
                [](void* raw) {
                    const auto& item = *static_cast<Item*>(raw);
                    item.log->push_back(item.id);
                },
                &items[i], priorities[i]);
        }
        gate.release.release();
    }
    REQUIRE((order == std::vector<int>{1, 3, 4, 0, 2}));
}

TEST_CASE("core/parallel/nested", "[unit][extended][parallel]") {
    struct State {
        Executor* executor{};
        int result{};
        std::binary_semaphore done{0};
    } state;
    ThreadPool pool(1);
    TERRA_REQUIRE_WORKERS(pool, 1);
    state.executor = &pool;
    pool.submit(
        [](void* raw) {
            auto& s = *static_cast<State*>(raw);
            std::array<int, 8> rows{};
            parallel_for(*s.executor, 0, 8, 1, [&](I i, I) {
                rows[static_cast<std::size_t>(i)] = parallel_reduce(
                    *s.executor, 0, 9, 2, 0, [](I lo, I hi) { return static_cast<int>(hi - lo); },
                    [](int a, int b) { return a + b; });
            });
            for (int n : rows)
                s.result += n;
            s.done.release();
        },
        &state);
    // The test thread deliberately does no helping. The lone worker must make progress.
    state.done.acquire();
    REQUIRE(state.result == 72);
}

TEST_CASE("core/parallel/cancel", "[unit][extended][parallel]") {
    InlineExecutor inline_ex;
    CancelToken stop;
    int visited = 0;
    parallel_for(
        inline_ex, 0, 100, 1,
        [&](I, I) {
            if (++visited == 3)
                stop.request();
        },
        &stop);
    REQUIRE(visited == 3);
    ThreadPool pool(2);
    TERRA_REQUIRE_WORKERS(pool, 2);
    std::atomic<int> started{0};
    parallel_for(pool, 0, 100, 1, [&](I, I) { ++started; }, &stop);
    REQUIRE(started.load() == 0);
    CancelToken live;
    // Hold both admitted blocks until cancellation. No third block may enter.
    std::counting_semaphore<2> entered(0), release(0);
    std::thread caller([&] {
        parallel_for(
            pool, 0, 100, 1,
            [&](I, I) {
                if (++started <= 2) {
                    entered.release();
                    release.acquire();
                }
            },
            &live);
    });
    entered.acquire();
    entered.acquire();
    live.request();
    release.release(2);
    caller.join();
    REQUIRE(started.load() == 2);
}

TEST_CASE("core/parallel/groups", "[unit][extended][parallel]") {
    Gate gate;
    ThreadPool pool(1);
    TERRA_REQUIRE_WORKERS(pool, 1);
    pool.submit(Gate::block, &gate);
    gate.entered.acquire();
    const auto caller = std::this_thread::get_id();
    std::thread::id ran;
    {
        TaskGroup group(pool);
        group.submit(
            [](void* raw) { *static_cast<std::thread::id*>(raw) = std::this_thread::get_id(); },
            &ran);
        group.wait();
        group.wait();
    }
    gate.release.release();
    REQUIRE(ran == caller);
    std::atomic<int> completed{0};
    {
        TaskGroup group(pool);
        for (int i = 0; i < 20000; ++i)
            group.submit([](void* raw) { ++*static_cast<std::atomic<int>*>(raw); }, &completed);
    }
    REQUIRE(completed.load() == 20000);
}

TEST_CASE("core/parallel/shutdown", "[unit][extended][parallel]") {
    std::atomic<int> completed{0};
    {
        ThreadPool pool(4);
        for (int i = 0; i < 10000; ++i)
            pool.submit([](void* raw) { ++*static_cast<std::atomic<int>*>(raw); }, &completed);
    }
    REQUIRE(completed.load() == 10000);
}

TEST_CASE("core/parallel/environment", "[unit][extended][parallel]") {
    const FpEnvGuard cleanup;
#if defined(TERRA_ARCH_X64)
    constexpr U altered = 0x1f80U | 0x8000U | 0x2000U;
#else
    constexpr U altered = 0x1000000U | 0x400000U;
#endif
    struct Stats {
        std::atomic<int> hooks{0}, valid{0};
    } stats;
    const auto task = [](void* raw) {
        if (fp_env_check().ok())
            ++static_cast<Stats*>(raw)->valid;
        terra::detail::write_control(altered);
    };
    terra::detail::write_control(altered);
    InlineExecutor ex;
    ex.submit(task, &stats);
    const bool restored = terra::detail::read_control() == altered;
    ThreadPool zero(0);
    zero.submit(task, &stats);
    const bool zero_restored = terra::detail::read_control() == altered;
    {
        ThreadPool pool(
            2,
            [](int i, void* raw) {
                if (i >= 0 && i < 2 && fp_env_check().ok())
                    ++static_cast<Stats*>(raw)->hooks;
            },
            &stats);
        TERRA_REQUIRE_WORKERS(pool, 2);
        for (int i = 0; i < 100; ++i)
            pool.submit(task, &stats);
    }
    const auto combined = parallel_reduce(
        zero, 0, 2, 1, 0, [](I, I) { return fp_env_check().ok() ? 1 : 0; },
        [](int a, int b) { return fp_env_check().ok() ? a + b : 0; });
    const bool reduce_restored = terra::detail::read_control() == altered;
    const FpEnvGuard normal;
    REQUIRE(restored);
    REQUIRE(zero_restored);
    REQUIRE(reduce_restored);
    REQUIRE(combined == 2);
    REQUIRE(stats.hooks.load() == 2);
    REQUIRE(stats.valid.load() == 102);
}

double sample(U bits) {
    return (static_cast<double>(bits >> 11) * 0x1p-53 - 0.5) * ((bits & 1U) ? 0x1p30 : 0x1p-10);
}
void jitter(U bits) {
    if ((bits & 7U) == 0)
        std::this_thread::yield();
    if ((bits & 1023U) == 0)
        std::this_thread::sleep_for(std::chrono::microseconds(1));
}

// Independent oracle: form adjacent pairs and compact each level in place.
double reference(const std::array<double, 53>& data, std::size_t grain) {
    std::array<double, 53> partial{};
    std::size_t n = 0;
    for (std::size_t i = 0; i < data.size(); ++i) {
        if (i % grain == 0)
            ++n;
        partial[n - 1] += data[i];
    }
    while (n > 1) {
        std::size_t dst = 0;
        for (std::size_t i = 0; i < n; i += 2) {
            partial[dst++] = i + 1 < n ? partial[i] + partial[i + 1] : partial[i];
        }
        n = dst;
    }
    return partial[0];
}

void run_determinism(int workers) {
    CAPTURE(workers);
    const FpEnvGuard guard;
    ThreadPool pool(workers);
    TERRA_REQUIRE_WORKERS(pool, workers);
    for (U round = 0; round < 2048; ++round) {
        const auto grain = static_cast<I>(1 + round % 9);
        std::array<double, 53> expected{}, actual{};
        std::array<std::atomic<unsigned>, 53> hits{};
        for (std::size_t i = 0; i < expected.size(); ++i)
            expected[i] = sample(rand_u64(round, i));
        std::atomic<bool> valid{true};
        parallel_for(pool, 0, 53, grain, [&](I lo, I hi) {
            if (lo < 0 || lo >= 53 || lo % grain != 0 ||
                hi != (lo + grain < 53 ? lo + grain : 53)) {
                valid = false;
                return;
            }
            jitter(rand_u64(round + 9000, static_cast<U>(lo)));
            for (I i = lo; i < hi; ++i) {
                const auto j = static_cast<std::size_t>(i);
                if (hits[j].fetch_add(1) == 0)
                    actual[j] = sample(rand_u64(round, j));
            }
        });
        const auto sum = parallel_reduce(
            pool, 0, 53, grain, 0.0,
            [&](I lo, I hi) {
                jitter(rand_u64(round + 11000, static_cast<U>(lo)));
                double result = 0;
                for (I i = lo; i < hi; ++i)
                    result += actual[static_cast<std::size_t>(i)];
                return result;
            },
            [](double x, double y) { return x + y; });
        bool ok = valid.load() &&
                  test::same_bits(sum, reference(expected, static_cast<std::size_t>(grain)));
        for (std::size_t j = 0; j < actual.size(); ++j)
            ok = ok && hits[j].load() == 1 && test::same_bits(actual[j], expected[j]);
        if (!ok) {
            CAPTURE(round, grain, sum);
            FAIL("Block coverage, output or reduction mismatch");
        }
    }
}

TEST_CASE("core/parallel/determinism/0", "[unit][extended][parallel]") {
    run_determinism(0);
}
TEST_CASE("core/parallel/determinism/1", "[unit][extended][parallel]") {
    run_determinism(1);
}
TEST_CASE("core/parallel/determinism/2", "[unit][extended][parallel]") {
    run_determinism(2);
}
TEST_CASE("core/parallel/determinism/7", "[unit][extended][parallel]") {
    run_determinism(7);
}
TEST_CASE("core/parallel/determinism/64", "[unit][extended][parallel]") {
    run_determinism(64);
}
} // namespace
