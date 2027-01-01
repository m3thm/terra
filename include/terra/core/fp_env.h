#pragma once
#include "terra/core/platform.h"

namespace terra {
namespace detail {
std::uint64_t read_control() noexcept;
void write_control(std::uint64_t value) noexcept;
} // namespace detail

struct FpEnvStatus {
    bool flush_to_zero;
    bool denormals_zero;
    bool wrong_rounding;
    bool traps_enabled;
    bool other_mode;
    bool ok() const noexcept {
        return !(flush_to_zero || denormals_zero || wrong_rounding || traps_enabled || other_mode);
    }
};

class FpEnvGuard {
  public:
    FpEnvGuard() noexcept;
    ~FpEnvGuard() noexcept;
    FpEnvGuard(const FpEnvGuard&) = delete;
    FpEnvGuard& operator=(const FpEnvGuard&) = delete;

  private:
    std::uint64_t saved_;
};

struct SelfTestReport {
    FpEnvStatus incoming;
    bool control, separate_ops, subnormals, nearest, precision, roots, safe_build;
    bool ok() const noexcept {
        return control && separate_ops && subnormals && nearest && precision && roots && safe_build;
    }
};

FpEnvStatus fp_env_check() noexcept;
SelfTestReport fp_selftest() noexcept;
} // namespace terra
