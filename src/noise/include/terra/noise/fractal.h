#pragma once
#include "terra/core/error.h"
#include "terra/core/math/vec.h"
#include "terra/noise/gradient.h"
#include <array>
#include <cstdint>

namespace terra::noise {

inline constexpr int kMaxOctaves = 24;
inline constexpr double kRidgedMean3 = 0x1.49374bc6a7efap-1;

struct FractalParams {
    double wavelength_m;
    std::int32_t octaves;
    double gain;
};

// Caller must hold an FpEnvGuard.
Result<void> validate(const FractalParams& params) noexcept;

class PreparedFractal3 {
  public:
    PreparedFractal3(const PreparedFractal3&) = default;
    PreparedFractal3& operator=(const PreparedFractal3&) = default;
    PreparedFractal3(PreparedFractal3&&) noexcept = default;
    PreparedFractal3& operator=(PreparedFractal3&&) noexcept = default;

    // Caller must hold an FpEnvGuard. Each coordinate must be finite with
    // absolute value at most the max_abs_position_m passed to prepare3().
    Sample3 fbm(math::Vec3d pos_m) const noexcept;
    Sample3 ridged(math::Vec3d pos_m) const noexcept;

    double fbm_grad_bound_per_m() const noexcept {
        return fbm_grad_bound_per_m_;
    }
    double ridged_grad_bound_per_m() const noexcept {
        return ridged_grad_bound_per_m_;
    }

  private:
    struct Octave {
        std::uint64_t key = 0;
        math::Vec3d offset{};
        double wavelength = 0.0;
        double amplitude = 0.0;
        double weight = 0.0;
    };

    PreparedFractal3() noexcept = default;

    std::array<Octave, kMaxOctaves> octaves_{};
    int count_ = 0;
    double total_ = 0.0;
    double max_abs_position_m_ = 0.0;
    double fbm_grad_bound_per_m_ = 0.0;
    double ridged_grad_bound_per_m_ = 0.0;

    friend Result<PreparedFractal3> prepare3(std::uint64_t key, const FractalParams& params,
                                             double min_wavelength_m,
                                             double max_abs_position_m) noexcept;
};

// Caller must hold an FpEnvGuard. Returns InvalidArgument for any invalid
// parameter, cutoff, position bound or non-finite conservative bound.
Result<PreparedFractal3> prepare3(std::uint64_t key, const FractalParams& params,
                                  double min_wavelength_m, double max_abs_position_m) noexcept;

// Trusted convenience wrappers. Caller must hold an FpEnvGuard. Invalid
// parameters, positions or cutoffs abort in Release as well as Debug.
Sample3 fbm3(std::uint64_t key, const FractalParams& params, math::Vec3d pos_m,
             double min_wavelength_m) noexcept;
Sample3 ridged3(std::uint64_t key, const FractalParams& params, math::Vec3d pos_m,
                double min_wavelength_m) noexcept;

} // namespace terra::noise
