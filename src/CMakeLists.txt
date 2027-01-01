set(xxhash_header "${PROJECT_SOURCE_DIR}/third_party/xxhash/xxhash.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${xxhash_header}")
file(SHA256 "${xxhash_header}" xxhash_sha)
if(NOT xxhash_sha STREQUAL "17973c0dc49d9854ca26caa191f0e12f7a424b68858d9a78de3860d959d85e4b")
    message(FATAL_ERROR "Expected the unmodified xxHash v0.8.3 header with LF endings")
endif()

set(terra_math_ports
    detmath/sin.cpp detmath/cos.cpp detmath/tan.cpp
    detmath/asin.cpp detmath/acos.cpp detmath/atan.cpp detmath/atan2.cpp
    detmath/exp.cpp detmath/exp2.cpp detmath/log.cpp detmath/log2.cpp
    detmath/pow.cpp detmath/hypot.cpp detmath/cbrt.cpp
    detmath/kernel_sin.cpp detmath/kernel_cos.cpp detmath/kernel_tan.cpp
    detmath/kernel_rem_pio2.cpp detmath/kernel_rem_pio2_large.cpp)

add_library(terra_core STATIC
    version.cpp
    fp_env.cpp
    log.cpp
    memory.cpp
    hash.cpp
    parallel.cpp
    ${terra_math_ports})
add_library(Terra::core ALIAS terra_core)

if(TERRA_CORE_GIT_CHECKOUT)
    add_custom_target(terra_verify_revision
        COMMAND "${CMAKE_COMMAND}"
            "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
            "-DTERRA_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
            "-DTERRA_EXPECTED_REVISION=${TERRA_CORE_REVISION}"
            -P "${PROJECT_SOURCE_DIR}/src/cmake/TerraVerifyRevision.cmake"
        VERBATIM)
    add_dependencies(terra_core terra_verify_revision)
endif()

# Record only completed archives. The target path selects the build configuration.
add_custom_command(TARGET terra_core POST_BUILD
    COMMAND "${CMAKE_COMMAND}"
        "-Darchive=$<TARGET_FILE:terra_core>"
        "-Drevision=${TERRA_CORE_REVISION}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/TerraRecordBuild.cmake"
    VERBATIM)

terra_settings(terra_core)
target_include_directories(terra_core
    PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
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
set_property(SOURCE parallel.cpp APPEND PROPERTY COMPILE_OPTIONS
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

set(terra_build_type "${CMAKE_BUILD_TYPE}")
if("${terra_build_type}" STREQUAL "")
    set(terra_build_type "multi-config")
endif()

if(MSVC)
    if("${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
        set(terra_cxx_runtime "MultiThreadedDebugDLL")
    else()
        set(terra_cxx_runtime "MultiThreadedDLL")
    endif()
    if(DEFINED CMAKE_MSVC_RUNTIME_LIBRARY AND
       NOT "${CMAKE_MSVC_RUNTIME_LIBRARY}" STREQUAL "")
        set(terra_cxx_runtime "${CMAKE_MSVC_RUNTIME_LIBRARY}")
    endif()
    set(terra_fp_policy "/fp:precise")
else()
    set(terra_cxx_runtime "system C++ runtime")
    set(terra_fp_policy "-fno-fast-math -ffp-contract=off")
endif()

set(terra_instrumentation "none")
if(TERRA_CORE_ENABLE_PROFILING)
    set(terra_instrumentation "tracy")
endif()
if(NOT TERRA_CORE_SANITIZE STREQUAL "none")
    string(APPEND terra_instrumentation "+${TERRA_CORE_SANITIZE}")
endif()

set(terra_abi
    "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}-${CMAKE_SIZEOF_VOID_P}")

set_target_properties(terra_core PROPERTIES
    EXPORT_NAME core
    EXPORT_PROPERTIES "TERRA_CORE_REVISION;TERRA_CORE_VERSION;TERRA_CORE_COMPILER_ID;TERRA_CORE_COMPILER_VERSION;TERRA_CORE_CXX_RUNTIME;TERRA_CORE_ABI;TERRA_CORE_BUILD_TYPE;TERRA_CORE_FP_POLICY;TERRA_CORE_INSTRUMENTATION"
    TERRA_CORE_REVISION "${TERRA_CORE_REVISION}"
    TERRA_CORE_VERSION "${PROJECT_VERSION}"
    TERRA_CORE_COMPILER_ID "${CMAKE_CXX_COMPILER_ID}"
    TERRA_CORE_COMPILER_VERSION "${CMAKE_CXX_COMPILER_VERSION}"
    TERRA_CORE_CXX_RUNTIME "${terra_cxx_runtime}"
    TERRA_CORE_ABI "${terra_abi}"
    TERRA_CORE_BUILD_TYPE "${terra_build_type}"
    TERRA_CORE_FP_POLICY "${terra_fp_policy}"
    TERRA_CORE_INSTRUMENTATION "${terra_instrumentation}")
