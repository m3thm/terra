find_package(Catch2 3 CONFIG REQUIRED)

add_executable(terra_tests
    tests/core/version_test.cpp
    tests/core/fp_env_test.cpp
)

terra_settings(terra_tests)

target_link_libraries(terra_tests PRIVATE
    Terra::core
    Catch2::Catch2WithMain
)

include(Catch)

catch_discover_tests(terra_tests PROPERTIES LABELS unit)
