function(terra_apply_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /w44244 /w44267 /w44456 /w44457 /w44458 /w44459 /utf-8 /permissive- /Zc:__cplusplus /Zc:preprocessor)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion
            -Wsign-conversion -Wshadow -Werror=double-promotion -Wold-style-cast -Wnon-virtual-dtor
            -Woverloaded-virtual -Wcast-align -Wnull-dereference -Wformat=2 -Wimplicit-fallthrough)
    endif()
endfunction()
