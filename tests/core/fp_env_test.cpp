#include "terra/core/fp_env.h"
#include <catch2/catch_test_macros.hpp>

TEST_CASE("core/fp/selftest", "[unit]") {
    const auto r = terra::fp_selftest();
    CHECK(r.control);
    CHECK(r.separate_ops);
    CHECK(r.subnormals);
    CHECK(r.nearest);
    CHECK(r.precision);
    CHECK(r.roots);
    CHECK(r.safe_build);
}

TEST_CASE("core/fp/restore", "[unit]") {
    terra::FpEnvGuard cleanup;
    const auto normal = terra::detail::read_control();
#if defined(TERRA_ARCH_X64)
    constexpr std::uint64_t changed = 0x1f80 | 0x8000 | 0x2000;
#else
    constexpr std::uint64_t changed = 0x1000000 | 0x400000;
#endif
    terra::detail::write_control(changed);
    const auto report = terra::fp_selftest();
    const auto after = terra::detail::read_control();
    terra::detail::write_control(normal);
    CHECK(report.incoming.flush_to_zero);
    CHECK(report.incoming.wrong_rounding);
    CHECK(report.ok());
    CHECK(after == changed);
}

TEST_CASE("core/fp/status", "[unit]") {
    terra::FpEnvGuard cleanup;
    const auto normal = terra::detail::read_control();
#if defined(TERRA_ARCH_X64)
    terra::detail::write_control(normal | 0x40);
    const auto daz = terra::fp_env_check();
    terra::detail::write_control(normal & ~std::uint64_t{0x80});
    const auto unmasked = terra::fp_env_check();
    terra::detail::write_control(normal | 0x20);
    const auto sticky = terra::fp_env_check();
    terra::detail::write_control(normal);
    CHECK(daz.denormals_zero);
    CHECK(unmasked.traps_enabled);
    CHECK(sticky.ok());
#else
    terra::detail::write_control(normal | 0x2000000);
    const auto default_nan = terra::fp_env_check();
    terra::detail::write_control(normal);
    CHECK(default_nan.other_mode);
#endif
}
