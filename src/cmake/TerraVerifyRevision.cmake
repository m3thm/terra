if(NOT DEFINED TERRA_EXPECTED_REVISION OR "${TERRA_EXPECTED_REVISION}" STREQUAL "")
    set(TERRA_EXPECTED_REVISION "@TERRA_CORE_REVISION@")
endif()
if(NOT DEFINED TERRA_SOURCE_DIR OR "${TERRA_SOURCE_DIR}" STREQUAL "")
    set(TERRA_SOURCE_DIR "@PROJECT_SOURCE_DIR@")
endif()
if(NOT DEFINED GIT_EXECUTABLE OR "${GIT_EXECUTABLE}" STREQUAL "")
    set(GIT_EXECUTABLE "@GIT_EXECUTABLE@")
endif()

execute_process(
    COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
    WORKING_DIRECTORY "${TERRA_SOURCE_DIR}"
    OUTPUT_VARIABLE actual_revision
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE result)

if(NOT result EQUAL 0)
    message(FATAL_ERROR
        "Unable to verify Terra Core source revision.")
endif()

if(NOT "${actual_revision}" STREQUAL
       "${TERRA_EXPECTED_REVISION}")
    message(FATAL_ERROR
        "Terra Core source revision changed. "
        "Reconfigure the build directory before continuing.")
endif()
