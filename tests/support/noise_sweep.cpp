#include "golden.h"
#include "terra/core/fp_env.h"
#include "terra/core/rng.h"
#include "terra/noise/fractal.h"
#include "terra/noise/gradient.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace terra::test {
namespace {
using noise::Period2;
using noise::Sample2;
using noise::Sample3;

constexpr std::size_t kSamples = 4096;

std::vector<math::Vec2d> make_positions() {
    constexpr std::array<math::Vec2d, 16> boundary = {{
        {0.0, 0.0},
        {-0.0, 0.0},
        {1.0, -1.0},
        {-1.0, 1.0},
        {0.5, 0.5},
        {-0.5, -0.5},
        {1.25, -2.75},
        {-1000.125, 4096.75},
        {0.25, 0.0},
        {0.0, -0.75},
        {-3.5, -3.5},
        {1024.125, 1024.875},
        {0x1p50, -0x1p50},
        {0x1p50 - 0.25, 0x1p50 - 0.75},
        {-0x1p50 + 0.25, -0x1p50 + 0.75},
        {-0x1p50, 0x1p50},
    }};

    std::vector<math::Vec2d> positions;
    positions.reserve(kSamples);
    for (std::size_t i = 0; i < boundary.size(); ++i)
        positions.push_back(boundary[i]);

    Xoshiro256ss rng(0x6732616469656e74ULL);
    while (positions.size() < kSamples) {
        const auto cell_x = static_cast<std::int64_t>(rng.next_u64() % 8192ULL) - 4096;
        const auto cell_y = static_cast<std::int64_t>(rng.next_u64() % 8192ULL) - 4096;
        const double fx = uniform_f64(rng);
        const double fy = uniform_f64(rng);
        positions.push_back({static_cast<double>(cell_x) + fx, static_cast<double>(cell_y) + fy});
    }
    return positions;
}

std::vector<math::Vec3d> make_positions3() {
    constexpr std::array<math::Vec3d, 16> boundary = {{
        {0.0, 0.0, 0.0},
        {-0.0, 0.0, -0.0},
        {1.0, -1.0, 1.0},
        {-1.0, 1.0, -1.0},
        {0.5, 0.5, 0.5},
        {-0.5, -0.5, -0.5},
        {1.25, -2.75, 3.5},
        {-1000.125, 4096.75, 0.3125},
        {0.25, 0.0, -0.75},
        {0.0, -0.75, 0.25},
        {-3.5, -3.5, -3.5},
        {1024.125, 1024.875, -1024.375},
        {0x1p50, -0x1p50, 0x1p50},
        {0x1p50 - 0.25, 0x1p50 - 0.75, -0x1p50 + 0.25},
        {-0x1p50 + 0.25, -0x1p50 + 0.75, 0x1p50 - 0.25},
        {-0x1p50, 0x1p50, -0x1p50},
    }};

    std::vector<math::Vec3d> positions;
    positions.reserve(kSamples);
    for (std::size_t i = 0; i < boundary.size(); ++i)
        positions.push_back(boundary[i]);

    Xoshiro256ss rng(0x6733616469656e74ULL);
    while (positions.size() < kSamples) {
        const auto cell_x = static_cast<std::int64_t>(rng.next_u64() % 8192ULL) - 4096;
        const auto cell_y = static_cast<std::int64_t>(rng.next_u64() % 8192ULL) - 4096;
        const auto cell_z = static_cast<std::int64_t>(rng.next_u64() % 8192ULL) - 4096;
        const double fx = uniform_f64(rng);
        const double fy = uniform_f64(rng);
        const double fz = uniform_f64(rng);
        positions.push_back({static_cast<double>(cell_x) + fx, static_cast<double>(cell_y) + fy,
                             static_cast<double>(cell_z) + fz});
    }
    return positions;
}

void record_sample(GoldenRecorder& g, math::Vec2d p, const Sample2& s) {
    g.add_f64(p.x);
    g.add_f64(p.y);
    g.add_f64(s.value);
    g.add_f64(s.grad.x);
    g.add_f64(s.grad.y);
}

void record_sample(GoldenRecorder& g, math::Vec3d p, const Sample3& s) {
    g.add_f64(p.x);
    g.add_f64(p.y);
    g.add_f64(p.z);
    g.add_f64(s.value);
    g.add_f64(s.grad.x);
    g.add_f64(s.grad.y);
    g.add_f64(s.grad.z);
}
} // namespace

std::vector<std::string> noise_sweeps() {
    const FpEnvGuard guard;
    const auto positions = make_positions();
    const auto positions3 = make_positions3();
    const auto key = derive_key(42, "test.noise.golden");
    std::vector<std::string> lines;

    {
        GoldenRecorder g("noise.gradient2");
        g.add_u64(key);
        for (std::size_t i = 0; i < positions.size(); ++i)
            record_sample(g, positions[i], noise::gradient2(key, positions[i]));
        lines.push_back(g.finish("4096 samples: 16 boundary cases and 4080 seeded draws"));
    }

    {
        GoldenRecorder g("noise.gradient3");
        g.add_u64(key);
        for (std::size_t i = 0; i < positions3.size(); ++i)
            record_sample(g, positions3[i], noise::gradient3(key, positions3[i]));
        lines.push_back(g.finish("4096 samples: 16 boundary cases and 4080 seeded draws"));
    }

    {
        constexpr std::array<Period2, 10> periods = {{
            {0, 0},
            {7, 0},
            {0, 7},
            {7, 11},
            {1, 1},
            {2, 2},
            {13, 2},
            {2, 13},
            {std::int64_t{1} << 40, std::int64_t{1} << 40},
            {std::int64_t{1} << 40, 3},
        }};
        GoldenRecorder g("noise.periodic2");
        g.add_u64(key);
        for (std::size_t i = 0; i < positions.size(); ++i) {
            const auto period = periods[i % periods.size()];
            g.add_u64(static_cast<std::uint64_t>(period.x));
            g.add_u64(static_cast<std::uint64_t>(period.y));
            record_sample(g, positions[i], noise::gradient2(key, positions[i], period));
        }
        lines.push_back(g.finish("4096 samples, 10 period patterns, key 42"));
    }

    {
        constexpr noise::FractalParams params{64.0, 6, 0.5};
        constexpr std::array<double, 3> cutoffs = {0.0, 24.0, 64.0};
        GoldenRecorder fbm("noise.fbm");
        GoldenRecorder ridged("noise.ridged");
        fbm.add_u64(key);
        ridged.add_u64(key);
        for (std::size_t i = 0; i < positions3.size(); ++i) {
            const double cutoff = cutoffs[i % cutoffs.size()];
            fbm.add_f64(cutoff);
            record_sample(fbm, positions3[i], noise::fbm3(key, params, positions3[i], cutoff));
            ridged.add_f64(cutoff);
            record_sample(ridged, positions3[i],
                          noise::ridged3(key, params, positions3[i], cutoff));
        }
        lines.push_back(fbm.finish("4096 samples: 16 boundary cases and 4080 seeded draws; "
                                   "lambda 64 m, 6 octaves, gain 0.5, cutoffs 0/24/64 m cycle"));
        lines.push_back(ridged.finish("4096 samples: 16 boundary cases and 4080 seeded draws; "
                                      "lambda 64 m, 6 octaves, gain 0.5, cutoffs 0/24/64 m cycle"));
    }

    {
        constexpr noise::FractalParams base_params{96.0, 5, 0.5};
        constexpr noise::WarpParams warp{{64.0, 4, 0.5}, 24.0};
        constexpr std::array<double, 3> cutoffs = {0.0, 24.0, 48.0};
        GoldenRecorder g("noise.warp");
        g.add_u64(key);
        for (std::size_t i = 0; i < positions3.size(); ++i) {
            const double cutoff = cutoffs[i % cutoffs.size()];
            g.add_f64(cutoff);
            record_sample(g, positions3[i],
                          noise::warped3(key, base_params, warp, positions3[i], cutoff));
        }
        lines.push_back(g.finish("4096 samples: 16 boundary cases and 4080 seeded draws; "
                                 "base lambda 96 m, 5 octaves, gain 0.5; warp lambda 64 m, "
                                 "4 octaves, gain 0.5, strength 24 m; cutoffs 0/24/48 m cycle"));
    }

    return lines;
}

} // namespace terra::test
