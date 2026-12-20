#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "versioning.hpp"

TEST_SUITE_BEGIN("versioning");

TEST_CASE("cbor_versioning")
{
  test_versioning<cereal::CborInputArchive, cereal::CborOutputArchive>();
}

#if CEREAL_THREAD_SAFE
TEST_CASE("cbor_versioning_threading")
{
  test_versioning_threading<cereal::CborInputArchive, cereal::CborOutputArchive>();
}
#endif // CEREAL_THREAD_SAFE

TEST_SUITE_END();
