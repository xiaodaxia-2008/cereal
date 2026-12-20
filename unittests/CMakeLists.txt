file(GLOB TESTS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "*.cpp")
list(FILTER TESTS EXCLUDE REGEX "^dll_polymorphic_.*\\.cpp$")

foreach(TEST_SOURCE ${TESTS})
    string(REPLACE ".cpp" "" TEST_TARGET "${TEST_SOURCE}")
    set(TEST_TARGET "test_${TEST_TARGET}")

    add_executable(${TEST_TARGET} "${TEST_SOURCE}")
    target_link_libraries(${TEST_TARGET} PRIVATE cereal::cereal)
    if(MSVC)
        target_compile_options(${TEST_TARGET} PRIVATE /W3 /Zc:preprocessor /utf-8)
    endif()
    add_test(NAME "${TEST_TARGET}" COMMAND "${TEST_TARGET}" --skip-benchmarks)
endforeach()

# Cross-DLL polymorphic registration test
add_library(dll_polymorphic_lib SHARED dll_polymorphic_lib.cpp)
target_link_libraries(dll_polymorphic_lib PUBLIC cereal::cereal)
if(MSVC)
    target_compile_options(dll_polymorphic_lib PRIVATE /W3 /Zc:preprocessor /utf-8)
endif()

add_executable(test_dll_polymorphic dll_polymorphic_test.cpp)
target_link_libraries(test_dll_polymorphic PRIVATE dll_polymorphic_lib cereal::cereal)
if(MSVC)
    target_compile_options(test_dll_polymorphic PRIVATE /W3 /Zc:preprocessor /utf-8)
endif()
add_test(NAME test_dll_polymorphic COMMAND test_dll_polymorphic --skip-benchmarks)

add_subdirectory(cpp17)

add_test(
    NAME test_cmake_config_module
    COMMAND ${CMAKE_COMMAND}
        -DCONFIG=$<CONFIG>
        -DCMAKE_BUILD_TYPE=$<IF:$<BOOL:${CMAKE_BUILD_TYPE}>,${CMAKE_BUILD_TYPE},RelWithDebInfo>
        -DCMAKE_GENERATOR=${CMAKE_GENERATOR}
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake-config-module.cmake"
)
