find_package(Catch2 3 CONFIG REQUIRED)

# Build-local reference set for the retained Core fixtures. Recreated from an
# explicit allowlist so Config records cannot leak into the Core golden check.
set(terra_golden_root "${CMAKE_CURRENT_BINARY_DIR}/golden")
set(terra_golden_v0 "${terra_golden_root}/generator-v0")
file(REMOVE_RECURSE "${terra_golden_root}")
file(MAKE_DIRECTORY "${terra_golden_v0}")
foreach(fixture IN ITEMS algebra.txt hash.txt math.txt parallel.txt rng.txt)
    configure_file("${PROJECT_SOURCE_DIR}/golden/generator-v0/${fixture}"
        "${terra_golden_v0}/${fixture}" COPYONLY)
endforeach()

add_library(terra_test_support STATIC
    tests/support/hash_sweep.cpp
    tests/support/rng_sweep.cpp
    tests/support/math_sweep.cpp
    tests/support/algebra_sweep.cpp
    tests/support/parallel_sweep.cpp
)
terra_settings(terra_test_support)
target_include_directories(terra_test_support PUBLIC tests/support)
target_link_libraries(terra_test_support PUBLIC Terra::core)

add_executable(terra_golden tests/golden_main.cpp)
terra_settings(terra_golden)
target_compile_definitions(terra_golden PRIVATE TERRA_GOLDEN_ROOT="${terra_golden_root}")
target_link_libraries(terra_golden PRIVATE terra_test_support)

# Keep the regular reference comparisons independent. A shortage of workers in
# the exact parallel sweep must not hide an algebra, hash, math or RNG failure.
foreach(area IN ITEMS algebra hash math rng)
    add_test(NAME golden/${area}/check COMMAND terra_golden --check ${area})
    set_tests_properties(golden/${area}/check PROPERTIES LABELS "quick;golden")
endforeach()

add_test(NAME golden/parallel/check COMMAND terra_golden --check parallel)
set_tests_properties(golden/parallel/check PROPERTIES
    LABELS "extended;golden"
    SKIP_RETURN_CODE 77)

# Test-only simulation of a machine that cannot create the requested workers.
add_test(NAME golden/parallel/simulated-short COMMAND terra_golden --check parallel)
set_tests_properties(golden/parallel/simulated-short PROPERTIES
    LABELS "extended;golden"
    ENVIRONMENT "TERRA_TEST_PARALLEL_WORKER_LIMIT=1"
    SKIP_RETURN_CODE 77)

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
    tests/core/parallel_quick.cpp
    tests/core/log_lifetime.cpp
)

terra_settings(terra_tests)
target_include_directories(terra_tests PRIVATE "${PROJECT_BINARY_DIR}/generated")
target_compile_definitions(terra_tests PRIVATE TERRA_ULP_FILE="${PROJECT_SOURCE_DIR}/tests/data/math.bin")

target_link_libraries(terra_tests PRIVATE
    terra_test_support
    Catch2::Catch2WithMain
)

include(Catch)

# Extended covers exact-capacity and full-stress cases; everything else is quick.
catch_discover_tests(terra_tests
    TEST_SPEC "~[extended]"
    TEST_LIST terra_tests_quick
    PROPERTIES LABELS quick
)
catch_discover_tests(terra_tests
    TEST_SPEC "[extended]"
    TEST_LIST terra_tests_extended
    PROPERTIES LABELS extended
)

# A fresh process per case keeps global allocator installation isolated.
add_executable(terra_memory_probe tests/core/memory_probe.cpp)
terra_settings(terra_memory_probe)
target_link_libraries(terra_memory_probe PRIVATE Terra::core)
foreach(mode IN ITEMS custom overflow oom assertion)
    add_test(NAME core/memory/${mode} COMMAND terra_memory_probe ${mode})
    set_tests_properties(core/memory/${mode} PROPERTIES LABELS quick)
endforeach()

add_executable(terra_allocator_startup tests/core/allocator_startup.cpp)
terra_settings(terra_allocator_startup)
target_link_libraries(terra_allocator_startup PRIVATE Terra::core)
foreach(mode IN ITEMS default-first custom-first)
    add_test(NAME core/allocator/${mode} COMMAND terra_allocator_startup ${mode})
    set_tests_properties(core/allocator/${mode} PROPERTIES LABELS quick)
endforeach()
