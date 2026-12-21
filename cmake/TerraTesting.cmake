find_package(Catch2 3 CONFIG REQUIRED)

add_executable(terra_tests
    tests/core/version_test.cpp
    tests/core/fp_env_test.cpp
    tests/core/utilities_test.cpp
    tests/core/bytes_test.cpp
    tests/core/hash_test.cpp
)

terra_settings(terra_tests)

set(hash_reference "${PROJECT_SOURCE_DIR}/golden/generator-v0/hash.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${hash_reference}")
file(STRINGS "${hash_reference}" hash_line REGEX "^hash[.]sweep  ")
string(REGEX MATCH "^hash[.]sweep  ([0-9a-f]+)  #" matched "${hash_line}")
set(hash_expected "${CMAKE_MATCH_1}")
string(LENGTH "${hash_expected}" hash_length)
if(NOT hash_length EQUAL 32)
    message(FATAL_ERROR "Invalid hash.sweep entry in ${hash_reference}")
endif()
target_compile_definitions(terra_tests PRIVATE TERRA_HASH_EXPECTED="${hash_expected}")

target_link_libraries(terra_tests PRIVATE
    Terra::core
    Catch2::Catch2WithMain
)

include(Catch)

catch_discover_tests(terra_tests PROPERTIES LABELS unit)

# A fresh process per case keeps global allocator installation isolated.
add_executable(terra_memory_probe tests/core/memory_probe.cpp)
terra_settings(terra_memory_probe)
target_link_libraries(terra_memory_probe PRIVATE Terra::core)
foreach(mode IN ITEMS custom overflow oom assertion)
    add_test(NAME core/memory/${mode} COMMAND terra_memory_probe ${mode})
    set_tests_properties(core/memory/${mode} PROPERTIES LABELS unit)
endforeach()
