file(GLOB TESTS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "*.cpp")

foreach(TEST_SOURCE ${TESTS})
    string(REPLACE ".cpp" "" TEST_TARGET "${TEST_SOURCE}")
    set(TEST_TARGET "test_cpp17_${TEST_TARGET}")

    add_executable(${TEST_TARGET} "${TEST_SOURCE}")
    target_link_libraries(${TEST_TARGET} PRIVATE cereal::cereal)
    if(MSVC)
        target_compile_options(${TEST_TARGET} PRIVATE /W3 /Zc:preprocessor /utf-8)
    endif()
    add_test(NAME "${TEST_TARGET}" COMMAND "${TEST_TARGET}" --skip-benchmarks)
endforeach()
