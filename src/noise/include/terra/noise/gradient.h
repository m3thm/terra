#pragma once
#include "terra/core/math/vec.h"
#include <cstdint>

namespace terra::noise {

// Conservative analytic per-lattice-unit gradient magnitude bound (D01).
inline constexpr double kMaxGrad2 = 16.0;
inline constexpr double kMaxGrad3 = 16.0;
// Observed prototype estimates from M1 section 7.1, informational only.
inline constexpr double kObservedMaxGrad2 = 3.07;
inline constexpr double kObservedMaxGrad3 = 3.66;

struct Sample2 {
    double value;
    math::Vec2d grad;
};

struct Sample3 {
    double value;
    math::Vec3d grad;
};

struct Period2 {
    std::int64_t x = 0;
    std::int64_t y = 0;
};

// Caller must hold an FpEnvGuard. Inputs are finite with magnitude <= 2^50;
// periods are in [0, 2^40]. These are trusted preconditions checked by assertion.
Sample2 gradient2(std::uint64_t key, math::Vec2d p, Period2 period = {}) noexcept;

// Caller must hold an FpEnvGuard. Coordinates are finite with magnitude <= 2^50.
// These are trusted preconditions checked by assertion. 3D noise is not periodic.
Sample3 gradient3(std::uint64_t key, math::Vec3d p) noexcept;

} // namespace terra::noise
