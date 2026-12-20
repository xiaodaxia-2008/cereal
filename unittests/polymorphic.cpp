#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "polymorphic.hpp"

TEST_SUITE_BEGIN("polymorphic");

TEST_CASE("cbor_polymorphic")
{
  test_polymorphic<cereal::CborInputArchive, cereal::CborOutputArchive>();
}

TEST_CASE("cbor_polymorphic_alias")
{
  test_polymorphic_alias<cereal::CborInputArchive, cereal::CborOutputArchive>();
}

#if CEREAL_THREAD_SAFE
TEST_CASE("cbor_polymorphic_threading")
{
  test_polymorphic_threading<cereal::CborInputArchive, cereal::CborOutputArchive>();
}
#endif // CEREAL_THREAD_SAFE

TEST_SUITE_END();
