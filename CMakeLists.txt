cmake_minimum_required(VERSION 3.25)

option(TERRA_CORE_BUILD_TESTS "Build unit tests" OFF)
option(TERRA_CORE_BUILD_BENCH "Build Google Benchmark programs" OFF)
option(TERRA_CORE_BUILD_FUZZ "Build libFuzzer harnesses" OFF)
option(TERRA_CORE_ENABLE_PROFILING "Enable Tracy zones" OFF)

if(TERRA_CORE_BUILD_TESTS)
    list(APPEND VCPKG_MANIFEST_FEATURES tests)
endif()
if(TERRA_CORE_BUILD_BENCH)
    list(APPEND VCPKG_MANIFEST_FEATURES benchmarks)
endif()
if(TERRA_CORE_ENABLE_PROFILING)
    list(APPEND VCPKG_MANIFEST_FEATURES profiling)
endif()

project(TerraCore VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TERRA_CORE_WARNINGS_AS_ERRORS "Fail on warnings" OFF)
set(TERRA_CORE_SANITIZE none CACHE STRING "Sanitizer mode")
set_property(CACHE TERRA_CORE_SANITIZE PROPERTY STRINGS
    none address undefined address+undefined thread)
if(NOT TERRA_CORE_SANITIZE MATCHES "^(none|address|undefined|address[+]undefined|thread)$")
    message(FATAL_ERROR "Unsupported sanitizer")
endif()

include(cmake/TerraModule.cmake)
include(cmake/TerraVersion.cmake)
add_subdirectory(src/core)

if(TERRA_CORE_BUILD_TESTS)
    enable_testing()
    include(cmake/TerraTesting.cmake)
endif()

if(TERRA_CORE_BUILD_BENCH)
    find_package(benchmark CONFIG REQUIRED)
    add_executable(terra_bench
        bench/hash_bench.cpp
        bench/algebra_bench.cpp
        bench/parallel_bench.cpp)
    terra_settings(terra_bench)
    target_link_libraries(terra_bench PRIVATE Terra::core benchmark::benchmark_main)
endif()

if(TERRA_CORE_BUILD_FUZZ)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR MSVC)
        message(FATAL_ERROR "Use upstream Clang with libFuzzer")
    endif()
    target_compile_options(terra_core PRIVATE -fsanitize=fuzzer-no-link)
    add_executable(terra_fuzz_bytes fuzz/bytes.cpp)
    terra_settings(terra_fuzz_bytes)
    target_link_libraries(terra_fuzz_bytes PRIVATE Terra::core)
    target_compile_options(terra_fuzz_bytes PRIVATE -fsanitize=fuzzer)
    target_link_options(terra_fuzz_bytes PRIVATE -fsanitize=fuzzer)
endif()
