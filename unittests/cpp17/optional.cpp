#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "optional.hpp"

TEST_SUITE_BEGIN("std_optional");

TEST_CASE("cbor_std_optional")
{
  test_std_optional<cereal::CborInputArchive, cereal::CborOutputArchive>();
}

TEST_SUITE_END();
