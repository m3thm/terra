#include "golden.h"
#include "terra/core/parallel.h"
#include "terra/core/rng.h"
#include <array>

namespace terra::test {
std::string parallel_sweep() {
    const FpEnvGuard guard;
    GoldenRecorder recorder("parallel.blocks");
    constexpr auto key = derive_key(42, "parallel");
    constexpr std::int64_t n = 4099;
    for (int workers : {0, 1, 2, 7, 64}) {
        ThreadPool pool(workers);
        if (pool.worker_count() != workers)
            return {};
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
