#include "terra/core/error.h"
#include "terra/core/fp_env.h"
#include "terra/core/generator_version.h"
#include "terra/terra.h"
#include <cstring>
#include <type_traits>

#if (defined(TERRA_EXPECT_ARM64) && !defined(TERRA_ARCH_ARM64)) ||                                 \
    (defined(TERRA_EXPECT_X64) && !defined(TERRA_ARCH_X64))
#error Wrong target architecture for nightly run
#endif

static_assert(sizeof(terra_status) == 4 && std::is_standard_layout_v<terra_allocator>);
static_assert(offsetof(terra_allocator, struct_size) == 0);
static_assert(TERRA_ABI_VERSION == 1);
static_assert(static_cast<terra_status>(terra::ErrorCode::Ok) == TERRA_OK);
static_assert(static_cast<terra_status>(terra::ErrorCode::InvalidArgument) ==
              TERRA_ERR_INVALID_ARGUMENT);
static_assert(static_cast<terra_status>(terra::ErrorCode::OutOfRange) == TERRA_ERR_OUT_OF_RANGE);
static_assert(static_cast<terra_status>(terra::ErrorCode::OutOfMemory) == TERRA_ERR_OUT_OF_MEMORY);
static_assert(static_cast<terra_status>(terra::ErrorCode::Io) == TERRA_ERR_IO);
static_assert(static_cast<terra_status>(terra::ErrorCode::Parse) == TERRA_ERR_PARSE);
static_assert(static_cast<terra_status>(terra::ErrorCode::Unsupported) == TERRA_ERR_UNSUPPORTED);
static_assert(static_cast<terra_status>(terra::ErrorCode::Cancelled) == TERRA_ERR_CANCELLED);
static_assert(static_cast<terra_status>(terra::ErrorCode::VersionMismatch) ==
              TERRA_ERR_VERSION_MISMATCH);
static_assert(static_cast<terra_status>(terra::ErrorCode::Corrupt) == TERRA_ERR_CORRUPT);
static_assert(static_cast<terra_status>(terra::ErrorCode::Internal) == TERRA_ERR_INTERNAL);

int main() {
    terra::FpEnvGuard restore;
    const auto normal = terra::detail::read_control();
#if defined(TERRA_ARCH_X64)
    constexpr std::uint64_t flush = 0x8000;
#else
    constexpr std::uint64_t flush = 0x1000000;
#endif
    terra::detail::write_control(normal | flush);
    const auto before = terra::detail::read_control();
    char report[320]{};
    const auto status = terra_selftest(report, sizeof report);
    const auto after = terra::detail::read_control();
    if (status != TERRA_OK || before != after || !(before & flush) ||
        !std::strstr(report, "host=adjusted") || !std::strstr(report, "golden=1"))
        return 1;
    return terra_generator_version() == terra::kGeneratorVersion ? 0 : 1;
}
