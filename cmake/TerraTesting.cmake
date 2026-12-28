find_package(Catch2 3 CONFIG REQUIRED)

add_library(terra_test_support STATIC
    tests/support/hash_sweep.cpp
    tests/support/rng_sweep.cpp
    tests/support/math_sweep.cpp
    tests/support/algebra_sweep.cpp
    tests/support/parallel_sweep.cpp
    tests/support/config_sweep.cpp
    tests/support/noise_sweep.cpp
)
terra_settings(terra_test_support)
target_include_directories(terra_test_support PUBLIC tests/support)
target_link_libraries(terra_test_support PUBLIC Terra::core Terra::config Terra::noise)

add_executable(terra_golden tests/golden_main.cpp)
terra_settings(terra_golden)
target_compile_definitions(terra_golden PRIVATE TERRA_GOLDEN_ROOT="${PROJECT_SOURCE_DIR}/golden")
target_link_libraries(terra_golden PRIVATE terra_test_support)
add_test(NAME golden/all/check COMMAND terra_golden --check)
set_tests_properties(golden/all/check PROPERTIES LABELS golden)

add_executable(terra_tests
    tests/support_test.cpp
    tests/core/version_test.cpp
    tests/core/fp_env_test.cpp
    tests/core/utilities_test.cpp
    tests/core/bytes_test.cpp
    tests/core/hash_test.cpp
    tests/core/rng_test.cpp
    tests/core/math_test.cpp
    tests/core/algebra_test.cpp
    tests/core/parallel_test.cpp
    tests/config/config_test.cpp
    tests/noise/gradient2_test.cpp
    tests/noise/gradient3_test.cpp
    tests/noise/fractal3_test.cpp
    tests/noise/warp3_test.cpp
)

terra_settings(terra_tests)
target_compile_definitions(terra_tests PRIVATE TERRA_ULP_FILE="${PROJECT_SOURCE_DIR}/tests/data/math.bin")

target_link_libraries(terra_tests PRIVATE
    terra_test_support
    Catch2::Catch2WithMain
)

include(Catch)

catch_discover_tests(terra_tests PROPERTIES LABELS unit)

# A fresh process per case keeps global allocator installation isolated.
add_executable(terra_memory_probe tests/core/memory_probe.cpp)
terra_settings(terra_memory_probe)
target_link_libraries(terra_memory_probe PRIVATE Terra::core Terra::noise)
foreach(mode IN ITEMS custom overflow oom assertion)
    add_test(NAME core/memory/${mode} COMMAND terra_memory_probe ${mode})
    set_tests_properties(core/memory/${mode} PROPERTIES LABELS unit)
endforeach()
add_test(NAME noise/fractal/no_alloc COMMAND terra_memory_probe noise)
set_tests_properties(noise/fractal/no_alloc PROPERTIES LABELS unit)
add_test(NAME noise/warp/precondition COMMAND terra_memory_probe warp_bounds)
set_tests_properties(noise/warp/precondition PROPERTIES LABELS unit)

add_executable(terra_config_export tools/config_export.cpp)
terra_settings(terra_config_export)
target_link_libraries(terra_config_export PRIVATE Terra::config)
