find_package(nlohmann_json 3.12.0 EXACT CONFIG REQUIRED)
terra_add_module(config src/config.cpp)
target_link_libraries(terra_config_obj PUBLIC Terra::core PRIVATE nlohmann_json::nlohmann_json)

# Keep RTTI metadata consistent with instrumented consumers for UBSan vptr checks.
if(NOT MSVC AND TERRA_SANITIZE MATCHES "undefined")
    set_property(SOURCE src/config.cpp APPEND PROPERTY COMPILE_OPTIONS -frtti)
endif()

# The manifest installs the package notice in the port's share directory.
if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
    install(FILES "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/nlohmann-json/copyright"
        DESTINATION "share/terra/third_party/nlohmann-json")
endif()
