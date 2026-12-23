set(xxhash_header "${PROJECT_SOURCE_DIR}/third_party/xxhash/xxhash.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${xxhash_header}")
file(SHA256 "${xxhash_header}" xxhash_sha)
if(NOT xxhash_sha STREQUAL "17973c0dc49d9854ca26caa191f0e12f7a424b68858d9a78de3860d959d85e4b")
    message(FATAL_ERROR "Expected the unmodified xxHash v0.8.3 header with LF endings")
endif()

terra_add_module(core src/version.cpp src/fp_env.cpp src/log.cpp src/memory.cpp src/hash.cpp)

find_package(Threads REQUIRED)
target_sources(terra_core_obj PRIVATE src/parallel.cpp)
target_link_libraries(terra_core_obj PUBLIC Threads::Threads)
# UBSan vptr checks in callers need type information from the executor definitions.
if(NOT MSVC AND TERRA_SANITIZE MATCHES "undefined")
    set_property(SOURCE src/parallel.cpp APPEND PROPERTY COMPILE_OPTIONS -frtti)
endif()

target_include_directories(terra_core_obj PUBLIC "${PROJECT_BINARY_DIR}/generated")
target_include_directories(terra_core_obj SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party/xxhash")

if(TERRA_ENABLE_PROFILING)
    find_package(Tracy CONFIG REQUIRED)
    target_compile_definitions(terra_core_obj PUBLIC TERRA_ENABLE_PROFILING=1)
    target_link_libraries(terra_core_obj PUBLIC Tracy::TracyClient)
endif()

set(math_ports
    src/detmath/sin.cpp src/detmath/cos.cpp src/detmath/tan.cpp
    src/detmath/asin.cpp src/detmath/acos.cpp src/detmath/atan.cpp src/detmath/atan2.cpp
    src/detmath/exp.cpp src/detmath/exp2.cpp src/detmath/log.cpp src/detmath/log2.cpp
    src/detmath/pow.cpp src/detmath/hypot.cpp src/detmath/cbrt.cpp
    src/detmath/kernel_sin.cpp src/detmath/kernel_cos.cpp src/detmath/kernel_tan.cpp
    src/detmath/kernel_rem_pio2.cpp src/detmath/kernel_rem_pio2_large.cpp
)
target_sources(terra_core_obj PRIVATE ${math_ports})
# Upstream C conversions are isolated to the imported translation units.
if(MSVC)
    set_source_files_properties(${math_ports} PROPERTIES COMPILE_OPTIONS
        "/wd4244;/wd4267;/wd4146;/wd4309;/wd4245;/wd4018;/wd4706;/wd4701;/wd4703")
else()
    set_source_files_properties(${math_ports} PROPERTIES COMPILE_OPTIONS
        "-Wno-old-style-cast;-Wno-conversion;-Wno-sign-conversion")
endif()
