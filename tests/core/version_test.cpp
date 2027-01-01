#include "terra/core/build_version.h"
#include "terra/core/version.h"

#include <catch2/catch_test_macros.hpp>
#include <string_view>

TEST_CASE("core/version/metadata", "[unit]") {
    CHECK(std::string_view{terra::library_version()} == TERRA_CORE_VERSION_STRING);
    CHECK(std::string_view{terra::library_version()} == "0.1.0");
    CHECK(std::string_view{terra::git_description()} == TERRA_CORE_DESCRIPTION);
    CHECK_FALSE(std::string_view{terra::git_description()}.empty());

    const std::string_view revision{TERRA_CORE_REVISION};
    CHECK(revision.size() == 40);
    CHECK(revision.find_first_not_of("0123456789abcdef") ==
          std::string_view::npos);
}
