#include "terra/core/version.h"
#include "terra/core/build_version.h"

namespace terra {
const char* library_version() noexcept {
    return TERRA_CORE_VERSION_STRING;
}

const char* git_description() noexcept {
    return TERRA_CORE_DESCRIPTION;
}
} // namespace terra
