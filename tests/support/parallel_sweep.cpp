#include "golden.h"
#include "terra/core/parallel.h"
#include "terra/core/rng.h"
#include <array>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>

namespace terra::test {
namespace {
int g_worker_limit = -1;
bool g_capacity_short = false;

int parse_worker_limit(const char* raw) {
    if (!raw || !*raw)
        return -1;
    char* end = nullptr;
    errno = 0;
    const long value = std::strtol(raw, &end, 10);
    if (errno != 0 || !end || *end != '\0' || value < 0 || value > INT_MAX)
        return -1;
    return static_cast<int>(value);
}

int configured_worker_limit() {
    if (g_worker_limit >= 0)
        return g_worker_limit;
#if defined(_MSC_VER)
    char* value = nullptr;
    std::size_t size = 0;
    if (_dupenv_s(&value, &size, "TERRA_TEST_PARALLEL_WORKER_LIMIT") != 0 || !value)
        return -1;
    const int result = parse_worker_limit(value);
    std::free(value);
    return result;
#else
    return parse_worker_limit(std::getenv("TERRA_TEST_PARALLEL_WORKER_LIMIT"));
#endif
}
} // namespace

void set_parallel_worker_limit_for_test(int limit) noexcept {
    g_worker_limit = limit;
}

int simulated_worker_limit() noexcept {
    return configured_worker_limit();
}

bool parallel_capacity_short() noexcept {
    return g_capacity_short;
}

std::string parallel_sweep() {
    const FpEnvGuard guard;
    g_capacity_short = false;
    const int limit = configured_worker_limit();
    GoldenRecorder recorder("parallel.blocks");
    constexpr auto key = derive_key(42, "parallel");
    constexpr std::int64_t n = 4099;
    for (int workers : {0, 1, 2, 7, 64}) {
        int pool_workers = workers;
        if (limit >= 0 && pool_workers > limit)
            pool_workers = limit;
        ThreadPool pool(pool_workers);
        const int actual = pool.worker_count();
        if (actual != workers) {
            std::fprintf(stderr,
                         "parallel_sweep unavailable: requested %d workers, actual %d\n",
                         workers, actual);
            g_capacity_short = true;
            return {};
        }
        std::array<double, static_cast<std::size_t>(n)> values{};
        for (std::int64_t grain : {1, 7, 64, 257}) {
            parallel_for(pool, 0, n, grain, [&](std::int64_t lo, std::int64_t hi) {
                for (auto i = lo; i < hi; ++i) {
                    const auto index = static_cast<std::size_t>(i);
                    const auto bits = rand_u64(key, index);
                    const double unit = static_cast<double>(bits >> 11) * 0x1p-53;
                    values[index] = (unit - 0.5) * ((bits & 1U) ? 0x1p30 : 0x1p-10);
                }
            });
            const double sum = parallel_reduce(
                pool, 0, n, grain, 0.0,
                [&](std::int64_t lo, std::int64_t hi) {
                    double partial = 0;
                    for (auto i = lo; i < hi; ++i)
                        partial += values[static_cast<std::size_t>(i)];
                    return partial;
                },
                [](double left, double right) { return left + right; });
            recorder.add_u64(static_cast<std::uint64_t>(workers));
            recorder.add_u64(static_cast<std::uint64_t>(grain));
            for (double x : values)
                recorder.add_f64(x);
            recorder.add_f64(sum);
        }
    }
    return recorder.finish("4099 values, 4 grains, 5 worker counts, key 42");
}
} // namespace terra::test
