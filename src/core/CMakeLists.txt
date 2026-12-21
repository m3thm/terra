terra_add_module(core src/version.cpp src/fp_env.cpp src/log.cpp src/memory.cpp)
target_include_directories(terra_core PUBLIC "${PROJECT_BINARY_DIR}/generated")

if(TERRA_ENABLE_PROFILING)
    find_package(Tracy CONFIG REQUIRED)
    target_compile_definitions(terra_core PUBLIC TERRA_ENABLE_PROFILING=1)
    target_link_libraries(terra_core PUBLIC Tracy::TracyClient)
endif()
