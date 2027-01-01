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

project(TerraCore VERSION 0.1.1 LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)

option(TERRA_CORE_WARNINGS_AS_ERRORS "Fail on warnings" OFF)
set(TERRA_CORE_SANITIZE none CACHE STRING "Sanitizer mode")
set_property(CACHE TERRA_CORE_SANITIZE PROPERTY STRINGS
    none address undefined address+undefined thread)
if(NOT TERRA_CORE_SANITIZE MATCHES "^(none|address|undefined|address[+]undefined|thread)$")
    message(FATAL_ERROR "Unsupported sanitizer")
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(src/cmake/TerraModule.cmake)
set_target_properties(terra_fp PROPERTIES EXPORT_NAME fp)
include(src/cmake/TerraVersion.cmake)
if(TERRA_CORE_GIT_CHECKOUT)
    configure_file(
        "${PROJECT_SOURCE_DIR}/src/cmake/TerraVerifyRevision.cmake"
        "${PROJECT_BINARY_DIR}/terra_verify_revision_install.cmake"
        @ONLY)
endif()
add_subdirectory(src)

set(terra_cmake_install_dir "${CMAKE_INSTALL_LIBDIR}/cmake/TerraCore")
configure_package_config_file(
    "${PROJECT_SOURCE_DIR}/src/cmake/TerraCoreConfig.cmake.in"
    "${PROJECT_BINARY_DIR}/TerraCoreConfig.cmake"
    INSTALL_DESTINATION "${terra_cmake_install_dir}"
    NO_SET_AND_CHECK_MACRO
    NO_CHECK_REQUIRED_COMPONENTS_MACRO)
write_basic_package_version_file(
    "${PROJECT_BINARY_DIR}/TerraCoreConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY ExactVersion)

if(TERRA_CORE_GIT_CHECKOUT)
    install(SCRIPT "${PROJECT_BINARY_DIR}/terra_verify_revision_install.cmake")
endif()

# Reconfiguring updates package metadata even when the archive is still old.
# Run before any install writes, including for Git-free source distributions.
install(CODE "
    set(_archive [==[$<TARGET_FILE:terra_core>]==])
    set(_revision [==[${TERRA_CORE_REVISION}]==])
")
install(CODE [[
    if(NOT EXISTS "${_archive}" OR NOT EXISTS "${_archive}.revision")
        message(FATAL_ERROR "Missing Core archive or build stamp. Rebuild terra_core before installing.")
    endif()
    file(READ "${_archive}.revision" _built)
    file(SHA256 "${_archive}" _digest)
    if(NOT "${_built}" STREQUAL "${_revision} ${_digest}")
        message(FATAL_ERROR "Stale Core archive. Rebuild terra_core before installing.")
    endif()
]])

install(TARGETS terra_core terra_fp
    EXPORT TerraCoreTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(EXPORT TerraCoreTargets
    NAMESPACE Terra::
    DESTINATION "${terra_cmake_install_dir}")
install(FILES
    "${PROJECT_BINARY_DIR}/TerraCoreConfig.cmake"
    "${PROJECT_BINARY_DIR}/TerraCoreConfigVersion.cmake"
    DESTINATION "${terra_cmake_install_dir}")

set(terra_public_headers
    include/terra/core/assert.h
    include/terra/core/bits.h
    include/terra/core/bytes.h
    include/terra/core/error.h
    include/terra/core/fp_env.h
    include/terra/core/generator_version.h
    include/terra/core/hash.h
    include/terra/core/log.h
    include/terra/core/memory.h
    include/terra/core/parallel.h
    include/terra/core/platform.h
    include/terra/core/profile.h
    include/terra/core/rng.h
    include/terra/core/time.h
    include/terra/core/version.h)
set(terra_math_headers
    include/terra/core/math/aabb.h
    include/terra/core/math/dd.h
    include/terra/core/math/detmath.h
    include/terra/core/math/mat.h
    include/terra/core/math/quat.h
    include/terra/core/math/vec.h)
install(FILES ${terra_public_headers}
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/terra/core")
install(FILES ${terra_math_headers}
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/terra/core/math")

set(terra_install_docdir "${CMAKE_INSTALL_DATADIR}/doc/TerraCore")
install(FILES LICENSE NOTICE THIRD_PARTY_NOTICES.md
    DESTINATION "${terra_install_docdir}")
install(FILES third_party/xxhash/LICENSE
    DESTINATION "${terra_install_docdir}/third_party/xxhash")
install(FILES third_party/musl/COPYRIGHT
    DESTINATION "${terra_install_docdir}/third_party/musl")

if(TERRA_CORE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(TERRA_CORE_BUILD_BENCH)
    find_package(benchmark CONFIG REQUIRED)
    add_executable(terra_bench
        tests/bench/hash_bench.cpp
        tests/bench/algebra_bench.cpp
        tests/bench/parallel_bench.cpp)
    terra_settings(terra_bench)
    target_link_libraries(terra_bench PRIVATE Terra::core benchmark::benchmark_main)
endif()

if(TERRA_CORE_BUILD_FUZZ)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR MSVC)
        message(FATAL_ERROR "Use upstream Clang with libFuzzer")
    endif()
    target_compile_options(terra_core PRIVATE -fsanitize=fuzzer-no-link)
    add_executable(terra_fuzz_bytes tests/fuzz/bytes.cpp)
    terra_settings(terra_fuzz_bytes)
    target_link_libraries(terra_fuzz_bytes PRIVATE Terra::core)
    target_compile_options(terra_fuzz_bytes PRIVATE -fsanitize=fuzzer)
    target_link_options(terra_fuzz_bytes PRIVATE -fsanitize=fuzzer)
endif()
