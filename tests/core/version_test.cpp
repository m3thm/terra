#include "terra/core/version.h"
#include "terra/version.h"

#include <catch2/catch_test_macros.hpp>
#include <string_view>

TEST_CASE("core/version/metadata", "[unit]") {
    CHECK(std::string_view{terra::library_version()} == TERRA_VERSION_STRING);
    CHECK_FALSE(std::string_view{terra::git_description()}.empty());
}
