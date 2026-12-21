terra_add_module(core src/version.cpp src/fp_env.cpp)
target_include_directories(terra_core PUBLIC "${PROJECT_BINARY_DIR}/generated")
