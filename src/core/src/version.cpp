#include "terra/core/version.h"
#include "terra/version.h"

namespace terra {
const char* library_version() noexcept {
    return TERRA_VERSION_STRING;
}

const char* git_description() noexcept {
    return TERRA_GIT_DESCRIPTION;
}
} // namespace terra
