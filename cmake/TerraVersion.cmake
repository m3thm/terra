find_package(Git QUIET)
set(TERRA_REVISION unknown)
if(Git_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/.git")
    execute_process(COMMAND "${GIT_EXECUTABLE}" describe --always --dirty --tags
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" OUTPUT_VARIABLE revision
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE status)
    if(status EQUAL 0)
        set(TERRA_REVISION "${revision}")
    endif()
endif()
configure_file(cmake/version.h.in generated/terra/version.h @ONLY ESCAPE_QUOTES)
