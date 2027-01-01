#include <terra/core/fp_env.h>
#include <terra/core/math/vec.h>
#include <terra/core/version.h>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {
void corrupt_fp_control(std::uint64_t control) {
#if defined(TERRA_ARCH_X64)
    terra::detail::write_control(control | 0x1f80 | 0x8000 | 0x2000);
#else
    terra::detail::write_control(control | 0x1000000 | 0x400000);
#endif
}
} // namespace

int main() {
#if defined(TERRA_PACKAGE_CONTRACTED)
    constexpr const char* mode = "contracted";
#else
    constexpr const char* mode = "strict";
#endif

    const bool incoming_ok = terra::fp_env_check().ok();
    const std::uint64_t saved_control = terra::detail::read_control();
    bool env_ok = false;
    bool selftest_ok = false;
    double value = 0.0;

    {
        terra::FpEnvGuard guard;
        env_ok = terra::fp_env_check().ok();
        selftest_ok = terra::fp_selftest().ok();

        volatile double a = 1.0 + 0x1p-27;
        volatile double b = 1.0 - 0x1p-27;
        const double x1 = a;
        const double y1 = b;
        value = terra::math::dot(terra::math::Vec2d{-1.0, x1},
                                 terra::math::Vec2d{1.0, y1});

        corrupt_fp_control(saved_control);
    }

    const bool restored = terra::detail::read_control() == saved_control &&
                          terra::fp_env_check().ok();

#if defined(TERRA_PACKAGE_CONTRACTED)
    const bool arithmetic_ok = value != 0.0 && std::signbit(value);
#else
    const bool arithmetic_ok = value == 0.0 && !std::signbit(value) &&
                               std::bit_cast<std::uint64_t>(value) == 0;
#endif

    const bool version_ok =
        std::string_view{terra::library_version()} == "0.1.0" &&
        !std::string_view{terra::git_description()}.empty();

    const bool ok = incoming_ok && env_ok && selftest_ok && restored &&
                    arithmetic_ok && version_ok;

    std::printf(
        "package numeric mode=%s ok=%d incoming=%d env=%d selftest=%d dot=%a restored=%d version=%s description=%s\n",
        mode, ok ? 1 : 0, incoming_ok ? 1 : 0, env_ok ? 1 : 0,
        selftest_ok ? 1 : 0, value, restored ? 1 : 0,
        terra::library_version(), terra::git_description());
    return ok ? 0 : 1;
}
