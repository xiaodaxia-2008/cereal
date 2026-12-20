get_filename_component(BINARY_DIR "${CMAKE_BINARY_DIR}/config_module_build" ABSOLUTE)
get_filename_component(INSTALL_DIR "${CMAKE_BINARY_DIR}/config_module_out" ABSOLUTE)

set(gen_args)
if(CMAKE_GENERATOR)
  list(APPEND gen_args -G "${CMAKE_GENERATOR}")
endif()

set(build_type_arg)
if(CMAKE_BUILD_TYPE)
  list(APPEND build_type_arg "-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}")
endif()

file(MAKE_DIRECTORY "${BINARY_DIR}/cereal")
execute_process(
  COMMAND "${CMAKE_COMMAND}"
    ${gen_args}
    ${build_type_arg}
    -DCEREAL_INSTALL=ON
    -DCEREAL_BUILD_TESTS=OFF
    "-DCMAKE_INSTALL_PREFIX=${INSTALL_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/.."
  WORKING_DIRECTORY "${BINARY_DIR}/cereal"
  RESULT_VARIABLE result
)
if(result)
  message(FATAL_ERROR "Cereal cmake configure-step failed")
endif()

set(build_config_args)
if(CONFIG)
  list(APPEND build_config_args --config "${CONFIG}")
endif()

execute_process(
  COMMAND "${CMAKE_COMMAND}"
    --build "${BINARY_DIR}/cereal"
    ${build_config_args}
    --target install
  RESULT_VARIABLE result
)
if(result)
  message(FATAL_ERROR "Cereal cmake install-step failed")
endif()

file(MAKE_DIRECTORY "${BINARY_DIR}/test_source")
file(WRITE "${BINARY_DIR}/test_source/CMakeLists.txt" "
  cmake_minimum_required(VERSION 3.24)
  project(cereal-test-config-module LANGUAGES CXX)
  find_package(cereal REQUIRED)
  add_executable(cereal-test-config-module main.cpp)
  target_link_libraries(cereal-test-config-module PRIVATE cereal::cereal)
  if(WIN32)
    add_custom_command(TARGET cereal-test-config-module POST_BUILD
      COMMAND \${CMAKE_COMMAND} -E copy_if_different
        \$<TARGET_FILE:cereal::cereal>
        \$<TARGET_FILE_DIR:cereal-test-config-module>
    )
  endif()
  enable_testing()
  add_test(NAME test-cereal-test-config-module COMMAND cereal-test-config-module)
")

file(WRITE "${BINARY_DIR}/test_source/main.cpp" "
  #include <cereal/archives/cbor.hpp>
  #include <sstream>
  #include <cstdlib>
  struct MyData
  {
    int x = 0, y = 0, z = 0;
    void set() { x = 1; y = 2; z = 3; }
    bool is_set() const { return x == 1 && y == 2 && z == 3; }
    template<class Archive>
    void serialize(Archive & archive)
    {
      archive( x, y, z );
    }
  };
  int main()
  {
    std::ostringstream os;
    {
      cereal::CborOutputArchive oarchive(os);
      MyData m1, m2, m3;
      m1.set(); m2.set(); m3.set();
      oarchive(m1, m2, m3);
    }
    std::istringstream is(os.str());
    {
      cereal::CborInputArchive iarchive(is);
      MyData m1, m2, m3;
      iarchive(m1, m2, m3);
      return (m1.is_set() && m2.is_set() && m3.is_set())
        ? EXIT_SUCCESS : EXIT_FAILURE;
    }
  }
")

file(MAKE_DIRECTORY "${BINARY_DIR}/test")
execute_process(
  COMMAND "${CMAKE_COMMAND}"
    ${gen_args}
    ${build_type_arg}
    "-DCMAKE_PREFIX_PATH=${INSTALL_DIR}"
    "${BINARY_DIR}/test_source"
  WORKING_DIRECTORY "${BINARY_DIR}/test"
  RESULT_VARIABLE result
)
if(result)
  message(FATAL_ERROR "Test cmake configure-step failed")
endif()

execute_process(
  COMMAND "${CMAKE_COMMAND}"
    --build "${BINARY_DIR}/test"
    ${build_config_args}
  RESULT_VARIABLE result
)
if(result)
  message(FATAL_ERROR "Test cmake build-step failed")
endif()

set(ctest_args)
if(CONFIG)
  list(APPEND ctest_args -C "${CONFIG}")
endif()
execute_process(
  COMMAND "${CMAKE_CTEST_COMMAND}" ${ctest_args} --output-on-failure
  WORKING_DIRECTORY "${BINARY_DIR}/test"
  RESULT_VARIABLE result
)
if(result)
  message(FATAL_ERROR "Test ctest run failed")
endif()
