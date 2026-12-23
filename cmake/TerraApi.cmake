include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
option(TERRA_BUILD_SHARED "Build the Terra shared library" ON)
find_package(Threads REQUIRED)

add_library(terra_api STATIC src/api/src/api.cpp)
add_library(Terra::api ALIAS terra_api)
if(MSVC)
    target_compile_options(terra_api PRIVATE /GR-)
else()
    target_compile_options(terra_api PRIVATE -fno-rtti)
endif()
terra_settings(terra_api)
target_include_directories(terra_api PUBLIC include)
target_compile_definitions(terra_api PUBLIC TERRA_STATIC)
target_link_libraries(terra_api PUBLIC Terra::core Terra::config)

function(terra_host target kind)
    add_library(${target} ${kind} src/api/src/api.cpp
        $<TARGET_OBJECTS:terra_core_obj> $<TARGET_OBJECTS:terra_config_obj>)
    terra_settings(${target})
    # A shared C client needs no C++ language feature requirement.
    set_property(TARGET ${target} PROPERTY INTERFACE_COMPILE_FEATURES "")
    if(MSVC)
        target_compile_options(${target} PRIVATE /GR-)
    else()
        target_compile_options(${target} PRIVATE -fno-rtti)
    endif()
    target_include_directories(${target} PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
        PRIVATE src/core/include)
    target_link_libraries(${target} PRIVATE Threads::Threads)
    if(TERRA_ENABLE_PROFILING)
        target_link_libraries(${target} PRIVATE Tracy::TracyClient)
    endif()
    add_library(Terra::${target} ALIAS ${target})
    install(TARGETS ${target} EXPORT TerraTargets
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
endfunction()

terra_host(terra_static STATIC)
target_compile_definitions(terra_static PUBLIC TERRA_STATIC)
if(TERRA_BUILD_SHARED)
    terra_host(terra SHARED)
    target_compile_definitions(terra PRIVATE TERRA_BUILD_DLL)
    set_target_properties(terra PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION 1)
    set(symbols "${PROJECT_SOURCE_DIR}/docs/abi/terra_symbols.txt")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${symbols}")
    file(STRINGS "${symbols}" names)
    set(exports "${CMAKE_CURRENT_BINARY_DIR}/terra.exports")
    if(APPLE)
        list(TRANSFORM names PREPEND "_")
        list(JOIN names "\n" lines)
        file(WRITE "${exports}" "${lines}\n")
        target_link_options(terra PRIVATE "LINKER:-exported_symbols_list,${exports}")
    elseif(UNIX)
        list(JOIN names ";\n" lines)
        file(WRITE "${exports}" "{ global: ${lines}; local: *; };\n")
        target_link_options(terra PRIVATE "LINKER:--version-script=${exports}")
    endif()
    if(UNIX)
        set_property(TARGET terra APPEND PROPERTY LINK_DEPENDS "${exports}")
    endif()
endif()

set(pkg "${CMAKE_INSTALL_LIBDIR}/cmake/Terra")
configure_package_config_file(cmake/TerraConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/TerraConfig.cmake" INSTALL_DESTINATION "${pkg}")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/TerraConfigVersion.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMinorVersion)
install(EXPORT TerraTargets NAMESPACE Terra:: DESTINATION "${pkg}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/TerraConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/TerraConfigVersion.cmake" DESTINATION "${pkg}")
install(FILES include/terra/terra.h include/terra/terra_export.h
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/terra")
install(FILES LICENSE NOTICE THIRD_PARTY_NOTICES.md
    DESTINATION "${CMAKE_INSTALL_DATADIR}/terra")
install(FILES third_party/xxhash/LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/terra/third_party/xxhash")
install(FILES third_party/musl/COPYRIGHT DESTINATION "${CMAKE_INSTALL_DATADIR}/terra/third_party/musl")
