set(TERRA_CORE_SOURCE_REVISION "" CACHE STRING
    "Immutable full source revision for Git-free release archives")

set(_terra_git_sha "")
set(_terra_git_description "")
set(TERRA_CORE_GIT_CHECKOUT OFF)
find_package(Git QUIET)
if(EXISTS "${PROJECT_SOURCE_DIR}/.git" AND NOT Git_FOUND)
    message(FATAL_ERROR "Git checkout requires Git to validate source identity")
endif()
if(Git_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/.git")
    set(TERRA_CORE_GIT_CHECKOUT ON)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --absolute-git-dir
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        OUTPUT_VARIABLE _terra_git_dir
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    set_property(DIRECTORY APPEND PROPERTY
        CMAKE_CONFIGURE_DEPENDS
        "${_terra_git_dir}/HEAD")

    execute_process(
        COMMAND "${GIT_EXECUTABLE}" symbolic-ref -q HEAD
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        OUTPUT_VARIABLE _terra_git_ref
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE _terra_symbolic_status)
    if(_terra_symbolic_status EQUAL 0)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" rev-parse
                --path-format=absolute
                --git-path "${_terra_git_ref}"
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
            OUTPUT_VARIABLE _terra_ref_path
            OUTPUT_STRIP_TRAILING_WHITESPACE
            COMMAND_ERROR_IS_FATAL ANY)
        if(EXISTS "${_terra_ref_path}")
            set_property(DIRECTORY APPEND PROPERTY
                CMAKE_CONFIGURE_DEPENDS
                "${_terra_ref_path}")
        endif()
    endif()

    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse
            --path-format=absolute
            --git-path packed-refs
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        OUTPUT_VARIABLE _terra_packed_refs
        OUTPUT_STRIP_TRAILING_WHITESPACE
        COMMAND_ERROR_IS_FATAL ANY)
    if(EXISTS "${_terra_packed_refs}")
        set_property(DIRECTORY APPEND PROPERTY
            CMAKE_CONFIGURE_DEPENDS
            "${_terra_packed_refs}")
    endif()

    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        OUTPUT_VARIABLE _terra_git_sha
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE _terra_git_status)
    string(LENGTH "${_terra_git_sha}" _terra_git_sha_len)
    if(NOT _terra_git_status EQUAL 0 OR
       NOT _terra_git_sha MATCHES "^[0-9a-f]+$" OR
       NOT _terra_git_sha_len EQUAL 40)
        message(FATAL_ERROR "Unable to read the full source revision from Git")
    endif()

    execute_process(
        COMMAND "${GIT_EXECUTABLE}" describe --always --dirty --tags
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        OUTPUT_VARIABLE _terra_git_description
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE _terra_describe_status)
    if(NOT _terra_describe_status EQUAL 0 OR
       _terra_git_description STREQUAL "")
        message(FATAL_ERROR "Unable to describe the source revision from Git")
    endif()
endif()

set(TERRA_CORE_REVISION "")
if(NOT "${TERRA_CORE_SOURCE_REVISION}" STREQUAL "")
    string(LENGTH "${TERRA_CORE_SOURCE_REVISION}" _terra_supplied_revision_len)
    if(NOT "${TERRA_CORE_SOURCE_REVISION}" MATCHES "^[0-9a-f]+$" OR
       NOT _terra_supplied_revision_len EQUAL 40)
        message(FATAL_ERROR
            "TERRA_CORE_SOURCE_REVISION must be a full lowercase 40-character SHA")
    endif()
    if(NOT "${_terra_git_sha}" STREQUAL "")
        if(NOT "${TERRA_CORE_SOURCE_REVISION}" STREQUAL "${_terra_git_sha}")
            message(FATAL_ERROR
                "TERRA_CORE_SOURCE_REVISION '${TERRA_CORE_SOURCE_REVISION}' conflicts with Git HEAD '${_terra_git_sha}'")
        endif()
    endif()
    set(TERRA_CORE_REVISION "${TERRA_CORE_SOURCE_REVISION}")
elseif(NOT "${_terra_git_sha}" STREQUAL "")
    set(TERRA_CORE_REVISION "${_terra_git_sha}")
else()
    message(FATAL_ERROR
        "Missing source identity: configure a Git checkout or pass TERRA_CORE_SOURCE_REVISION as a full 40-character SHA")
endif()

if(NOT "${_terra_git_description}" STREQUAL "")
    set(TERRA_CORE_DESCRIPTION "${_terra_git_description}")
else()
    set(TERRA_CORE_DESCRIPTION "${TERRA_CORE_REVISION}")
endif()

file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/generated/terra/core")
configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/version.h.in"
    "${PROJECT_BINARY_DIR}/generated/terra/core/build_version.h"
    @ONLY ESCAPE_QUOTES)
