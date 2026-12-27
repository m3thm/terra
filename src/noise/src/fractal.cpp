#include "terra/noise/fractal.h"

#include "terra/core/hash.h"
#include "terra/core/math/detmath.h"
#include "terra/core/rng.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace terra::noise {
namespace {

constexpr double kCoordLimit = 0x1p50;
constexpr double kCoordMargin = 2.0;

Error invalid(const char* message) noexcept {
    return Error{ErrorCode::InvalidArgument, message};
}

Result<void> validate_params(const FractalParams& params, double* total_out) noexcept {
    if (!std::isfinite(params.wavelength_m) || !(params.wavelength_m > 0.0))
        return invalid("fractal wavelength must be finite and positive");
    if (params.octaves < 1 || params.octaves > kMaxOctaves)
        return invalid("fractal octaves must be in [1, 24]");
    if (!std::isfinite(params.gain) || !(params.gain > 0.0) || params.gain > 1.0)
        return invalid("fractal gain must be finite and in (0, 1]");

    double total = 0.0;
    double amplitude = 1.0;
    for (int o = 0; o < params.octaves; ++o) {
        total += amplitude;
        amplitude *= params.gain;
    }
    if (!std::isfinite(total) || !(total > 0.0))
        return invalid("fractal amplitude total is not finite");

    double bound = 0.0;
    double wavelength = params.wavelength_m;
    amplitude = 1.0;
    for (int o = 0; o < params.octaves; ++o) {
        if (!std::isfinite(wavelength) || !(wavelength > 0.0))
            return invalid("fractal wavelength underflowed");
        const double reciprocal = 1.0 / wavelength;
        if (!std::isfinite(reciprocal) || !(reciprocal > 0.0))
            return invalid("fractal wavelength reciprocal is not finite");
        const double term = amplitude * kMaxGrad3 / wavelength;
        if (!std::isfinite(term))
            return invalid("fractal gradient bound is not finite");
        bound += term;
        if (!std::isfinite(bound))
            return invalid("fractal gradient bound is not finite");
        if (o + 1 < params.octaves) {
            wavelength *= 0.5;
            amplitude *= params.gain;
        }
    }

    const double fbm_bound = bound / total;
    if (!std::isfinite(fbm_bound) || !std::isfinite(4.0 * fbm_bound))
        return invalid("fractal gradient bound is not finite");
    if (total_out)
        *total_out = total;
    return {};
}

void require_position(math::Vec3d p, double max_abs_position_m) noexcept {
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
        !(math::abs(p.x) <= max_abs_position_m) || !(math::abs(p.y) <= max_abs_position_m) ||
        !(math::abs(p.z) <= max_abs_position_m)) {
        std::abort();
    }
}

} // namespace

Result<void> validate(const FractalParams& params) noexcept {
    return validate_params(params, nullptr);
}

Result<PreparedFractal3> prepare3(std::uint64_t key, const FractalParams& params,
                                  double min_wavelength_m, double max_abs_position_m) noexcept {
    if (!std::isfinite(min_wavelength_m) || min_wavelength_m < 0.0)
        return invalid("minimum wavelength must be finite and non-negative");
    if (!std::isfinite(max_abs_position_m) || max_abs_position_m < 0.0)
        return invalid("maximum position must be finite and non-negative");

    double total = 0.0;
    TERRA_TRY(validate_params(params, &total));

    PreparedFractal3 prepared;
    prepared.count_ = params.octaves;
    prepared.total_ = total;
    prepared.max_abs_position_m_ = max_abs_position_m;

    double amplitude = 1.0;
    double wavelength = params.wavelength_m;
    double accumulated = 0.0;
    for (int o = 0; o < params.octaves; ++o) {
        auto& record = prepared.octaves_[static_cast<std::size_t>(o)];
        record.key = derive_key(key, "octave", static_cast<std::uint64_t>(o));
        record.offset = {u64_to_unit_f64(rand_u64(record.key, 0)),
                         u64_to_unit_f64(rand_u64(record.key, 1)),
                         u64_to_unit_f64(rand_u64(record.key, 2))};
        record.wavelength = wavelength;
        record.amplitude = amplitude;

        double weight = 1.0;
        if (min_wavelength_m > 0.0) {
            if (wavelength <= min_wavelength_m) {
                weight = 0.0;
            } else {
                const double ratio = wavelength / min_wavelength_m;
                weight = ratio >= 2.0 ? 1.0 : ratio - 1.0;
            }
        }
        record.weight = weight;

        const double term = amplitude * weight * kMaxGrad3 / wavelength;
        if (!std::isfinite(term))
            return invalid("fractal gradient bound is not finite");
        accumulated += term;
        if (!std::isfinite(accumulated))
            return invalid("fractal gradient bound is not finite");

        if (o + 1 < params.octaves) {
            wavelength *= 0.5;
            amplitude *= params.gain;
        }
    }

    prepared.fbm_grad_bound_per_m_ = accumulated / total;
    if (!std::isfinite(prepared.fbm_grad_bound_per_m_))
        return invalid("fractal gradient bound is not finite");
    prepared.ridged_grad_bound_per_m_ = 4.0 * prepared.fbm_grad_bound_per_m_;
    if (!std::isfinite(prepared.ridged_grad_bound_per_m_))
        return invalid("ridged gradient bound is not finite");

    const double ratio = max_abs_position_m / wavelength;
    if (!(ratio <= kCoordLimit - kCoordMargin))
        return invalid("position bound exceeds safe noise input range");
    return prepared;
}

Sample3 PreparedFractal3::fbm(math::Vec3d pos_m) const noexcept {
    require_position(pos_m, max_abs_position_m_);
    double value = 0.0;
    math::Vec3d grad{};
    for (int o = 0; o < count_; ++o) {
        const auto& record = octaves_[static_cast<std::size_t>(o)];
        if (record.weight == 0.0)
            break;
        const math::Vec3d q = pos_m / record.wavelength + record.offset;
        const Sample3 n = gradient3(record.key, q);
        const double c = record.amplitude * record.weight;
        value += c * n.value;
        grad = grad + (c / record.wavelength) * n.grad;
    }
    value /= total_;
    grad.x /= total_;
    grad.y /= total_;
    grad.z /= total_;
    return {value, grad};
}

Sample3 PreparedFractal3::ridged(math::Vec3d pos_m) const noexcept {
    require_position(pos_m, max_abs_position_m_);
    double value = 0.0;
    math::Vec3d grad{};
    for (int o = 0; o < count_; ++o) {
        const auto& record = octaves_[static_cast<std::size_t>(o)];
        if (record.weight == 0.0) {
            value += record.amplitude * kRidgedMean3;
            continue;
        }
        const math::Vec3d q = pos_m / record.wavelength + record.offset;
        const Sample3 n = gradient3(record.key, q);
        const double qv = 1.0 - math::abs(n.value);
        const double sign = n.value > 0.0 ? 1.0 : (n.value < 0.0 ? -1.0 : 0.0);
        value +=
            record.amplitude * (record.weight * (qv * qv) + (1.0 - record.weight) * kRidgedMean3);
        grad = grad +
               (record.amplitude * record.weight * (-2.0 * qv * sign) / record.wavelength) * n.grad;
    }
    value /= total_;
    grad.x /= total_;
    grad.y /= total_;
    grad.z /= total_;
    return {value, grad};
}

Sample3 fbm3(std::uint64_t key, const FractalParams& params, math::Vec3d pos_m,
             double min_wavelength_m) noexcept {
    const double max_abs =
        math::max(math::abs(pos_m.x), math::max(math::abs(pos_m.y), math::abs(pos_m.z)));
    const auto prepared = prepare3(key, params, min_wavelength_m, max_abs);
    if (!prepared)
        std::abort();
    return prepared.value().fbm(pos_m);
}

Sample3 ridged3(std::uint64_t key, const FractalParams& params, math::Vec3d pos_m,
                double min_wavelength_m) noexcept {
    const double max_abs =
        math::max(math::abs(pos_m.x), math::max(math::abs(pos_m.y), math::abs(pos_m.z)));
    const auto prepared = prepare3(key, params, min_wavelength_m, max_abs);
    if (!prepared)
        std::abort();
    return prepared.value().ridged(pos_m);
}

} // namespace terra::noise
