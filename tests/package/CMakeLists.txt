cmake_minimum_required(VERSION 3.25)
project(TerraCorePackageClients LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)

set(TERRA_PACKAGE_VERSION "0.1.1" CACHE STRING "Version requested from TerraCore")
set(TERRA_PACKAGE_EXPECTED_REVISION "" CACHE STRING "Expected full Core source revision")
set(TERRA_PACKAGE_PREEXISTING "" CACHE STRING "Optional pre-existing target scenario")
option(TERRA_PACKAGE_CONFIGURE_ONLY "Stop after package validation" OFF)
option(TERRA_PACKAGE_CONTRACTED_SUPPORTED "Build deliberately contracted arithmetic client" OFF)

if(TERRA_PACKAGE_PREEXISTING STREQUAL "matching")
    add_library(Terra::core INTERFACE IMPORTED)
    add_library(Terra::fp INTERFACE IMPORTED)
    set_target_properties(Terra::core PROPERTIES
        TERRA_CORE_VERSION "${TERRA_PACKAGE_VERSION}"
        TERRA_CORE_REVISION "${TERRA_PACKAGE_EXPECTED_REVISION}")
elseif(TERRA_PACKAGE_PREEXISTING STREQUAL "wrong-version")
    add_library(Terra::core INTERFACE IMPORTED)
    add_library(Terra::fp INTERFACE IMPORTED)
    set_target_properties(Terra::core PROPERTIES
        TERRA_CORE_VERSION "9.9.9"
        TERRA_CORE_REVISION "${TERRA_PACKAGE_EXPECTED_REVISION}")
elseif(TERRA_PACKAGE_PREEXISTING STREQUAL "wrong-revision")
    add_library(Terra::core INTERFACE IMPORTED)
    add_library(Terra::fp INTERFACE IMPORTED)
    set_target_properties(Terra::core PROPERTIES
        TERRA_CORE_VERSION "${TERRA_PACKAGE_VERSION}"
        TERRA_CORE_REVISION "0000000000000000000000000000000000000000")
elseif(TERRA_PACKAGE_PREEXISTING STREQUAL "partial")
    add_library(Terra::core INTERFACE IMPORTED)
    set_target_properties(Terra::core PROPERTIES
        TERRA_CORE_VERSION "${TERRA_PACKAGE_VERSION}"
        TERRA_CORE_REVISION "${TERRA_PACKAGE_EXPECTED_REVISION}")
elseif(NOT "${TERRA_PACKAGE_PREEXISTING}" STREQUAL "")
    message(FATAL_ERROR
        "Unknown TERRA_PACKAGE_PREEXISTING='${TERRA_PACKAGE_PREEXISTING}'")
endif()

find_package(TerraCore ${TERRA_PACKAGE_VERSION} EXACT CONFIG REQUIRED)

if("${TERRA_PACKAGE_EXPECTED_REVISION}" STREQUAL "")
    message(FATAL_ERROR "TERRA_PACKAGE_EXPECTED_REVISION is required")
endif()

get_target_property(_terra_revision Terra::core TERRA_CORE_REVISION)
get_target_property(_terra_version Terra::core TERRA_CORE_VERSION)

if(NOT "${_terra_revision}" STREQUAL "${TERRA_PACKAGE_EXPECTED_REVISION}")
    message(FATAL_ERROR
        "Unexpected Core revision: got '${_terra_revision}', expected '${TERRA_PACKAGE_EXPECTED_REVISION}'")
endif()
if(NOT "${_terra_version}" STREQUAL "${TERRA_PACKAGE_VERSION}")
    message(FATAL_ERROR
        "Unexpected Core version: got '${_terra_version}', expected '${TERRA_PACKAGE_VERSION}'")
endif()

if(NOT TERRA_PACKAGE_CONFIGURE_ONLY)
    get_target_property(_terra_includes Terra::core INTERFACE_INCLUDE_DIRECTORIES)
    if(NOT _terra_includes)
        message(FATAL_ERROR "Terra::core has no installed include directory")
    endif()
    list(LENGTH _terra_includes _terra_include_count)
    if(NOT _terra_include_count EQUAL 1)
        message(FATAL_ERROR
            "Terra::core must expose exactly one include directory, got '${_terra_includes}'")
    endif()

    if("${TerraCore_DIR}" STREQUAL "")
        message(FATAL_ERROR "TerraCore_DIR is not set")
    endif()
    get_filename_component(_terra_prefix "${TerraCore_DIR}/../../.." ABSOLUTE)
    file(REAL_PATH "${_terra_includes}" _terra_include_real)
    file(REAL_PATH "${_terra_prefix}" _terra_prefix_real)

    string(REPLACE "\\" "/" _terra_include_slashes "${_terra_include_real}")
    string(REPLACE "\\" "/" _terra_prefix_slashes "${_terra_prefix_real}")
    string(TOLOWER "${_terra_include_slashes}" _terra_include_lower)
    string(TOLOWER "${_terra_prefix_slashes}" _terra_prefix_lower)

    if(NOT "${_terra_include_lower}" STREQUAL "${_terra_prefix_lower}/include")
        message(FATAL_ERROR
            "Terra::core include path '${_terra_include_real}' is not inside the relocated prefix '${_terra_prefix_real}'")
    endif()
    if(NOT EXISTS "${_terra_include_real}/terra/core/version.h")
        message(FATAL_ERROR
            "Installed headers are missing under '${_terra_include_real}'")
    endif()

    set(_terra_location "")
    get_target_property(_terra_configs Terra::core IMPORTED_CONFIGURATIONS)
    if(_terra_configs)
        foreach(_terra_config IN LISTS _terra_configs)
            get_target_property(_terra_candidate Terra::core
                IMPORTED_LOCATION_${_terra_config})
            if(_terra_candidate)
                set(_terra_location "${_terra_candidate}")
                break()
            endif()
        endforeach()
    endif()
    if(NOT _terra_location)
        get_target_property(_terra_candidate Terra::core IMPORTED_LOCATION)
        if(_terra_candidate)
            set(_terra_location "${_terra_candidate}")
        endif()
    endif()
    if(NOT _terra_location)
        message(FATAL_ERROR "Terra::core has no imported archive location")
    endif()

    file(REAL_PATH "${_terra_location}" _terra_location_real)
    string(REPLACE "\\" "/" _terra_location_slashes "${_terra_location_real}")
    string(TOLOWER "${_terra_location_slashes}" _terra_location_lower)
    string(FIND "${_terra_location_lower}" "${_terra_prefix_lower}/" _terra_location_pos)
    if(NOT _terra_location_pos EQUAL 0 OR
       NOT EXISTS "${_terra_location_real}")
        message(FATAL_ERROR
            "Terra::core archive '${_terra_location_real}' is not inside the relocated prefix '${_terra_prefix_real}'")
    endif()

    message(STATUS "TerraCore_DIR=${TerraCore_DIR}")
    message(STATUS "TerraCore_REVISION=${TerraCore_REVISION}")
    message(STATUS "TerraCore include=${_terra_include_real}")
    message(STATUS "TerraCore archive=${_terra_location_real}")

    foreach(_prop IN ITEMS
        TERRA_CORE_COMPILER_ID
        TERRA_CORE_COMPILER_VERSION
        TERRA_CORE_CXX_RUNTIME
        TERRA_CORE_ABI
        TERRA_CORE_BUILD_TYPE
        TERRA_CORE_FP_POLICY
        TERRA_CORE_INSTRUMENTATION)
        get_target_property(_value Terra::core "${_prop}")
        if("${_value}" STREQUAL "" OR "${_value}" MATCHES "-NOTFOUND$")
            message(FATAL_ERROR "Terra::core is missing build metadata ${_prop}")
        endif()
        message(STATUS "TerraCore ${_prop}=${_value}")
    endforeach()

    file(GLOB_RECURSE _terra_headers RELATIVE "${_terra_include_real}"
        "${_terra_include_real}/terra/core/*.h")
    list(SORT _terra_headers)
    list(LENGTH _terra_headers _terra_header_count)
    if(NOT _terra_header_count EQUAL 21)
        message(FATAL_ERROR
            "Expected 21 installed public headers, found ${_terra_header_count}")
    endif()

    set(_header_dir "${CMAKE_CURRENT_BINARY_DIR}/header_checks")
    file(MAKE_DIRECTORY "${_header_dir}")
    foreach(_header IN LISTS _terra_headers)
        string(MAKE_C_IDENTIFIER "${_header}" _header_id)
        set(_header_src "${_header_dir}/header_${_header_id}.cpp")
        file(WRITE "${_header_src}" "#include <${_header}>\n")
        add_library(header_${_header_id} OBJECT "${_header_src}")
        target_link_libraries(header_${_header_id} PRIVATE Terra::core)
    endforeach()

    enable_testing()

    add_executable(terra_package_numeric numeric.cpp)
    target_link_libraries(terra_package_numeric PRIVATE Terra::core Terra::fp)
    add_test(NAME package/numeric/strict COMMAND terra_package_numeric)

    add_executable(terra_package_executor executor.cpp)
    target_link_libraries(terra_package_executor PRIVATE Terra::core)
    add_test(NAME package/executor/default COMMAND terra_package_executor)

    add_executable(terra_package_executor_virtual_only executor.cpp)
    target_compile_definitions(terra_package_executor_virtual_only
        PRIVATE TERRA_PACKAGE_VIRTUAL_ONLY=1)
    if(MSVC)
        target_compile_options(terra_package_executor_virtual_only PRIVATE /GR-)
    else()
        target_compile_options(terra_package_executor_virtual_only PRIVATE -fno-rtti)
    endif()
    target_link_libraries(terra_package_executor_virtual_only PRIVATE Terra::core)
    add_test(NAME package/executor/virtual-only
        COMMAND terra_package_executor_virtual_only)

    if(TERRA_PACKAGE_CONTRACTED_SUPPORTED)
        if(MSVC AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64)$")
            add_executable(terra_package_numeric_contracted numeric.cpp)
            target_compile_definitions(terra_package_numeric_contracted
                PRIVATE TERRA_PACKAGE_CONTRACTED=1)
            target_compile_options(terra_package_numeric_contracted
                PRIVATE /fp:precise /fp:contract /arch:AVX2)
            target_link_libraries(terra_package_numeric_contracted
                PRIVATE Terra::core)
            add_test(NAME package/numeric/contracted
                COMMAND terra_package_numeric_contracted)
        elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
            add_executable(terra_package_numeric_contracted numeric.cpp)
            target_compile_definitions(terra_package_numeric_contracted
                PRIVATE TERRA_PACKAGE_CONTRACTED=1)
            target_compile_options(terra_package_numeric_contracted
                PRIVATE -mfma -ffp-contract=fast)
            target_link_libraries(terra_package_numeric_contracted
                PRIVATE Terra::core)
            add_test(NAME package/numeric/contracted
                COMMAND terra_package_numeric_contracted)
        else()
            message(STATUS
                "Contracted package probe unavailable for ${CMAKE_CXX_COMPILER_ID}")
        endif()
    endif()
endif()
