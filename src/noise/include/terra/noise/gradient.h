#pragma once
#include "terra/core/math/vec.h"
#include <cstdint>

namespace terra::noise {

// Conservative analytic per-lattice-unit gradient magnitude bound (D01).
inline constexpr double kMaxGrad2 = 16.0;
// Observed prototype estimate from M1 section 7.1, informational only.
inline constexpr double kObservedMaxGrad2 = 3.07;

struct Sample2 {
    double value;
    math::Vec2d grad;
};

struct Period2 {
    std::int64_t x = 0;
    std::int64_t y = 0;
};

// Caller must hold an FpEnvGuard. Inputs are finite with magnitude <= 2^50;
// periods are in [0, 2^40]. These are trusted preconditions checked by assertion.
Sample2 gradient2(std::uint64_t key, math::Vec2d p, Period2 period = {}) noexcept;

} // namespace terra::noise
