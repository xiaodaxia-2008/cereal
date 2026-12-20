#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "variant.hpp"

TEST_SUITE_BEGIN("std_variant");

TEST_CASE("cbor_std_variant")
{
  test_std_variant<cereal::CborInputArchive, cereal::CborOutputArchive>();
}

TEST_SUITE_END();
