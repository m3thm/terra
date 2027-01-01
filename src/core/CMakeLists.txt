set(xxhash_header "${PROJECT_SOURCE_DIR}/third_party/xxhash/xxhash.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${xxhash_header}")
file(SHA256 "${xxhash_header}" xxhash_sha)
if(NOT xxhash_sha STREQUAL "17973c0dc49d9854ca26caa191f0e12f7a424b68858d9a78de3860d959d85e4b")
    message(FATAL_ERROR "Expected the unmodified xxHash v0.8.3 header with LF endings")
endif()

set(terra_math_ports
    src/detmath/sin.cpp src/detmath/cos.cpp src/detmath/tan.cpp
    src/detmath/asin.cpp src/detmath/acos.cpp src/detmath/atan.cpp src/detmath/atan2.cpp
    src/detmath/exp.cpp src/detmath/exp2.cpp src/detmath/log.cpp src/detmath/log2.cpp
    src/detmath/pow.cpp src/detmath/hypot.cpp src/detmath/cbrt.cpp
    src/detmath/kernel_sin.cpp src/detmath/kernel_cos.cpp src/detmath/kernel_tan.cpp
    src/detmath/kernel_rem_pio2.cpp src/detmath/kernel_rem_pio2_large.cpp)

add_library(terra_core STATIC
    src/version.cpp
    src/fp_env.cpp
    src/log.cpp
    src/memory.cpp
    src/hash.cpp
    src/parallel.cpp
    ${terra_math_ports})
add_library(Terra::core ALIAS terra_core)

terra_settings(terra_core)
target_include_directories(terra_core
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${PROJECT_BINARY_DIR}/generated")
target_include_directories(terra_core SYSTEM PRIVATE
    "${PROJECT_SOURCE_DIR}/third_party/xxhash")

find_package(Threads REQUIRED)
target_link_libraries(terra_core PUBLIC Threads::Threads)

if(MSVC)
    target_compile_options(terra_core PRIVATE /GR-)
    set(terra_rtti_option /GR)
else()
    target_compile_options(terra_core PRIVATE -fno-rtti)
    set(terra_rtti_option -frtti)
endif()
# Source options are emitted after target and linked-interface options.
set_property(SOURCE src/parallel.cpp APPEND PROPERTY COMPILE_OPTIONS
    "${terra_rtti_option}")

# Upstream C conversions are isolated to the imported translation units.
if(MSVC)
    set_source_files_properties(${terra_math_ports} PROPERTIES COMPILE_OPTIONS
        "/wd4244;/wd4267;/wd4146;/wd4309;/wd4245;/wd4018;/wd4706;/wd4701;/wd4703")
else()
    set_source_files_properties(${terra_math_ports} PROPERTIES COMPILE_OPTIONS
        "-Wno-old-style-cast;-Wno-conversion;-Wno-sign-conversion")
endif()

if(TERRA_CORE_ENABLE_PROFILING)
    find_package(Tracy CONFIG REQUIRED)
    target_compile_definitions(terra_core PUBLIC TERRA_ENABLE_PROFILING=1)
    target_link_libraries(terra_core PUBLIC Tracy::TracyClient)
endif()
