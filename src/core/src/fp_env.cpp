#include "terra/core/fp_env.h"
#include <cmath>
#if defined(TERRA_ARCH_X64)
#include <xmmintrin.h>
#elif defined(_MSC_VER)
#include <intrin.h>
#endif

namespace terra {
namespace detail {
#if defined(TERRA_ARCH_ARM64) && defined(_MSC_VER)
constexpr int kFpcr = 0x5a20; // S3_3_C4_C4_0 in MSVC status-register encoding
#endif
std::uint64_t read_control() noexcept {
#if defined(TERRA_ARCH_X64)
    return _mm_getcsr();
#elif defined(_MSC_VER)
    return static_cast<std::uint64_t>(_ReadStatusReg(kFpcr));
#else
    std::uint64_t value;
    asm volatile("mrs %0, fpcr" : "=r"(value) : : "memory");
    return value;
#endif
}

void write_control(std::uint64_t value) noexcept {
#if defined(TERRA_ARCH_X64)
    _mm_setcsr(static_cast<unsigned>(value));
#elif defined(_MSC_VER)
    _WriteStatusReg(kFpcr, static_cast<__int64>(value));
#else
    asm volatile("msr fpcr, %0" : : "r"(value) : "memory");
#endif
}
} // namespace detail

FpEnvGuard::FpEnvGuard() noexcept : saved_(detail::read_control()) {
#if defined(TERRA_ARCH_X64)
    detail::write_control(0x1f80);
#else
    detail::write_control(0);
#endif
}

FpEnvGuard::~FpEnvGuard() noexcept {
    detail::write_control(saved_);
}

FpEnvStatus fp_env_check() noexcept {
    const auto v = detail::read_control();
#if defined(TERRA_ARCH_X64)
    // Ignore sticky exception flags in bits 0..5.
    return {(v & 0x8000) != 0, (v & 0x40) != 0, (v & 0x6000) != 0, (v & 0x1f80) != 0x1f80, false};
#else
    // FPCR: FZ, FIZ, RMode, trap enables, then any remaining mode.
    return {(v & 0x1000000) != 0, (v & 1) != 0, (v & 0xc00000) != 0, (v & 0x9f00) != 0,
            (v & ~std::uint64_t{0x1c09f01}) != 0};
#endif
}

SelfTestReport fp_selftest() noexcept {
    SelfTestReport r{};
    r.incoming = fp_env_check();
    FpEnvGuard guard;
    r.control = fp_env_check().ok();
    // Exact product is 1 - 2^-54. Separate rounding gives 1 before adding -1.
    volatile double a = 1.0 + 0x1p-27, b = 1.0 - 0x1p-27, c = -1.0;
    const double result = a * b + c;
    r.separate_ops = result == 0.0;

    volatile double d = 0x1p-1022, one = 1.0, two = 2.0;
    volatile float f = 0x1p-126f;
    r.subnormals = std::bit_cast<std::uint64_t>(d * 0x1p-52) == 1 &&
                   std::bit_cast<std::uint32_t>(f * 0x1p-23f) == 1;
    r.nearest = one + 0x1p-53 == 1.0 && one + 0x1.8p-53 == 0x1.0000000000001p0;
    volatile double big = 0x1p53;
    const double x = big;
    r.precision = FLT_EVAL_METHOD == 0 && (x + one) - x == 0.0;
    r.roots = std::sqrt(two) == 0x1.6a09e667f3bcdp0 && std::sqrt(two * two) == 2.0;
#if !defined(__FAST_MATH__) && !defined(_M_FP_FAST)
    r.safe_build = true;
#endif
    return r;
}
} // namespace terra
