add_library(terra_fp INTERFACE)
add_library(Terra::fp ALIAS terra_fp)

if(MSVC)
    target_compile_options(terra_fp INTERFACE
        "$<$<COMPILE_LANGUAGE:CXX>:/fp:precise>")
else()
    target_compile_options(terra_fp INTERFACE
        "$<$<COMPILE_LANGUAGE:CXX>:-fno-fast-math;-ffp-contract=off>")
endif()
