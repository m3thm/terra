terra_add_module(noise src/gradient.cpp src/fractal.cpp)
target_link_libraries(terra_noise_obj PUBLIC Terra::core)
