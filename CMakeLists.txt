cmake_minimum_required(VERSION 3.24)
project(cereal LANGUAGES CXX VERSION 1.3.2)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(CEREAL_INSTALL "Generate the install target" ${PROJECT_IS_TOP_LEVEL})
option(CEREAL_BUILD_TESTS "Build cereal unit tests" ${PROJECT_IS_TOP_LEVEL})

if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
endif()

add_library(cereal SHARED src/cbor.cpp src/cereal.cpp)
add_library(cereal::cereal ALIAS cereal)
target_compile_features(cereal PUBLIC cxx_std_23)
target_include_directories(cereal PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
if(MSVC)
    target_compile_options(cereal PRIVATE /bigobj /W3 /Zc:preprocessor /utf-8)
else()
    target_compile_options(cereal PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(CEREAL_INSTALL)
    set(config_destination "${CMAKE_INSTALL_LIBDIR}/cmake/cereal")
    configure_package_config_file(Config.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/cerealConfig.cmake"
        INSTALL_DESTINATION "${config_destination}")
    write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/cerealConfigVersion.cmake"
        COMPATIBILITY SameMajorVersion)

    install(TARGETS cereal EXPORT cerealTargets
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
    install(DIRECTORY include/cereal DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(EXPORT cerealTargets NAMESPACE cereal:: DESTINATION "${config_destination}")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/cerealConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/cerealConfigVersion.cmake"
        DESTINATION "${config_destination}")
endif()

if(CEREAL_BUILD_TESTS)
    enable_testing()
    add_subdirectory(unittests)
endif()
