#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "memory_cycles.hpp"

TEST_SUITE_BEGIN("memory_cycles");

TEST_CASE("cbor_memory_cycles")
{
  test_memory_cycles<cereal::CborInputArchive, cereal::CborOutputArchive>();
}

TEST_SUITE_END();
