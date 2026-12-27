#include "terra/noise/gradient.h"

#include "terra/core/assert.h"
#include "terra/core/hash.h"
#include "terra/core/math/detmath.h"

#include <cstddef>
#include <cstdint>

namespace terra::noise {
namespace {

// Limits are referenced only by TERRA_ASSERT, which is compiled out in Release.
[[maybe_unused]] constexpr double kCoordLimit = 0x1p50;
[[maybe_unused]] constexpr std::int64_t kPeriodLimit = std::int64_t{1} << 40;
constexpr double kScale2 = 0x1.52cf664144e19p-1;

// Exact small integer gradients in the order selected by hash >> 61.
constexpr double kGrad2[8][2] = {
    {1.0, 2.0},   {2.0, 1.0},   {2.0, -1.0}, {1.0, -2.0},
    {-1.0, -2.0}, {-2.0, -1.0}, {-2.0, 1.0}, {-1.0, 2.0},
};

constexpr double fade(double t) noexcept {
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

constexpr double dfade(double t) noexcept {
    return 30.0 * t * t * (t * (t - 2.0) + 1.0);
}

std::int64_t wrap_index(std::int64_t i, std::int64_t period) noexcept {
    if (period == 0)
        return i;
    const auto r = i % period;
    return r < 0 ? r + period : r;
}

} // namespace

Sample2 gradient2(std::uint64_t key, math::Vec2d p, Period2 period) noexcept {
    TERRA_ASSERT(p.x >= -kCoordLimit && p.x <= kCoordLimit, "gradient2 x coordinate out of range");
    TERRA_ASSERT(p.y >= -kCoordLimit && p.y <= kCoordLimit, "gradient2 y coordinate out of range");
    TERRA_ASSERT(period.x >= 0 && period.x <= kPeriodLimit, "gradient2 x period out of range");
    TERRA_ASSERT(period.y >= 0 && period.y <= kPeriodLimit, "gradient2 y period out of range");

    const double floor_x = math::floor(p.x);
    const double floor_y = math::floor(p.y);
    const auto ix = static_cast<std::int64_t>(floor_x);
    const auto iy = static_cast<std::int64_t>(floor_y);
    const double fx = p.x - floor_x;
    const double fy = p.y - floor_y;

    double d[4] = {};
    double gx[4] = {};
    double gy[4] = {};
    for (int c = 0; c < 4; ++c) {
        const int ox = c & 1;
        const int oy = c >> 1;
        const auto cx = wrap_index(ix + ox, period.x);
        const auto cy = wrap_index(iy + oy, period.y);
        const auto hash = hash_cell(key, cx, cy);
        const auto index = static_cast<std::size_t>(hash >> 61);
        const double g_x = kGrad2[index][0];
        const double g_y = kGrad2[index][1];
        gx[c] = g_x;
        gy[c] = g_y;
        const double dx = fx - static_cast<double>(ox);
        const double dy = fy - static_cast<double>(oy);
        d[c] = g_x * dx + g_y * dy;
    }

    const double u = fade(fx);
    const double w = fade(fy);
    const double k1 = d[1] - d[0];
    const double k2 = d[2] - d[0];
    const double k3 = d[0] - d[1] - d[2] + d[3];
    const double value = d[0] + u * k1 + w * k2 + u * w * k3;
    double grad_x =
        gx[0] + u * (gx[1] - gx[0]) + w * (gx[2] - gx[0]) + u * w * (gx[0] - gx[1] - gx[2] + gx[3]);
    double grad_y =
        gy[0] + u * (gy[1] - gy[0]) + w * (gy[2] - gy[0]) + u * w * (gy[0] - gy[1] - gy[2] + gy[3]);
    grad_x += dfade(fx) * (k1 + w * k3);
    grad_y += dfade(fy) * (k2 + u * k3);

    return {value * kScale2, {grad_x * kScale2, grad_y * kScale2}};
}

} // namespace terra::noise
