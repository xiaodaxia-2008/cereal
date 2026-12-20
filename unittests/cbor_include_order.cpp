#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Intentionally include cbor.hpp BEFORE cereal/types/*.hpp to verify
// two-phase ADL lookup works cleanly on MSVC C++23.
#include <cereal/archives/cbor.hpp>
#include <cereal/types/map.hpp>
#include <cereal/types/memory.hpp>
#include <cereal/types/string.hpp>
#include <cereal/types/vector.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>

TEST_SUITE_BEGIN("cbor_include_order");

TEST_CASE("cbor_header_before_types_headers")
{
    std::vector<int> o_vec = {1, 2, 3, -5, 42};
    std::map<std::string, int> o_map = {{"alpha", 10}, {"beta", 20}};
    auto o_ptr = std::make_shared<std::string>("shared_after_include");
    auto o_ptr2 = o_ptr;

    std::vector<std::byte> buf;
    {
        cereal::CborOutputArchive oar(buf);
        oar(cereal::make_nvp("vec", o_vec),
            cereal::make_nvp("map", o_map),
            cereal::make_nvp("p1", o_ptr),
            cereal::make_nvp("p2", o_ptr2));
    }

    std::vector<int> i_vec;
    std::map<std::string, int> i_map;
    std::shared_ptr<std::string> i_ptr;
    std::shared_ptr<std::string> i_ptr2;
    {
        cereal::CborInputArchive iar(buf);
        iar(cereal::make_nvp("vec", i_vec),
            cereal::make_nvp("map", i_map),
            cereal::make_nvp("p1", i_ptr),
            cereal::make_nvp("p2", i_ptr2));
    }

    CHECK_EQ(i_vec, o_vec);
    CHECK_EQ(i_map, o_map);
    REQUIRE(i_ptr);
    CHECK_EQ(i_ptr.get(), i_ptr2.get());
    CHECK_EQ(*i_ptr, *o_ptr);
}

TEST_SUITE_END();
