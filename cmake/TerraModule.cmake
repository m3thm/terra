include(${CMAKE_CURRENT_LIST_DIR}/TerraFpFlags.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/TerraWarnings.cmake)

function(terra_settings target)
    target_compile_features(${target} PUBLIC cxx_std_20)
    set_target_properties(${target} PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        COMPILE_WARNING_AS_ERROR "${TERRA_CORE_WARNINGS_AS_ERRORS}")
    terra_apply_warnings(${target})
    target_link_libraries(${target} PRIVATE terra_fp)
    if(NOT TERRA_CORE_SANITIZE STREQUAL "none")
        if(MSVC)
            message(FATAL_ERROR "Use a Linux Clang sanitizer preset")
        endif()
        string(REPLACE "+" "," modes "${TERRA_CORE_SANITIZE}")
        target_compile_options(${target} PRIVATE
            -fsanitize=${modes} -fno-omit-frame-pointer)
        target_link_options(${target} PUBLIC -fsanitize=${modes})
    endif()
endfunction()
