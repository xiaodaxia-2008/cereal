cmake_minimum_required(VERSION 3.24)
project(cereal LANGUAGES CXX VERSION 1.3.2)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(CEREAL_INSTALL "Generate the install target" ${PROJECT_IS_TOP_LEVEL})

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

    install(TARGETS cereal EXPORT cerealTargets)
    install(DIRECTORY include/cereal DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
        PATTERN "archives" EXCLUDE
        PATTERN "rapidjson" EXCLUDE
        PATTERN "rapidxml" EXCLUDE)
    install(FILES include/cereal/archives/cbor.hpp
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/cereal/archives")
    install(EXPORT cerealTargets NAMESPACE cereal:: DESTINATION "${config_destination}")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/cerealConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/cerealConfigVersion.cmake"
        DESTINATION "${config_destination}")
endif()
