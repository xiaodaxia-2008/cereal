#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "dll_polymorphic_lib.hpp"

#include <cereal/archives/cbor.hpp>
#include <cereal/types/memory.hpp>
#include <cereal/types/polymorphic.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

TEST_SUITE_BEGIN("dll_polymorphic");

TEST_CASE("cross_dll_roundtrip_dedup_esft_and_alias")
{
    auto o_base = dlltest::makeLeaf(7, 13, "cross_dll");
    auto o_same = o_base;

    std::vector<std::byte> buf;
    {
        cereal::CborOutputArchive oar(buf);
        oar(cereal::make_nvp("a", o_base), cereal::make_nvp("b", o_same));
    }

    // Original enable_shared_from_this must remain intact after save.
    CHECK(o_base->shared_from_this().get() == o_base.get());

    std::shared_ptr<dlltest::Base> i_base;
    std::shared_ptr<dlltest::Base> i_same;
    {
        cereal::CborInputArchive iar(buf);
        iar(cereal::make_nvp("a", i_base), cereal::make_nvp("b", i_same));
    }

    REQUIRE(i_base);
    CHECK(i_base.get() == i_same.get());
    CHECK(i_base->shared_from_this().get() == i_base.get());
    CHECK_EQ(i_base->kind(), "Leaf");
    CHECK_EQ(i_base->id(), 7);
    auto leaf = std::dynamic_pointer_cast<dlltest::Leaf>(i_base);
    REQUIRE(leaf);
    CHECK_EQ(leaf->midVal(), 13);
    CHECK_EQ(leaf->name(), "cross_dll");

    // Verify legacy alias registered in DLL resolves on load.
    std::string raw(reinterpret_cast<char const *>(buf.data()), buf.size());
    std::string const canonical = "dlltest::LeafNew";
    std::string const legacy = "dlltest::LeafOld";
    auto const pos = raw.find(canonical);
    REQUIRE(pos != std::string::npos);
    raw.replace(pos, canonical.size(), legacy);

    std::shared_ptr<dlltest::Base> i_alias;
    std::shared_ptr<dlltest::Base> i_alias2;
    {
        cereal::CborInputArchive iar(std::span<std::uint8_t const>(
            reinterpret_cast<std::uint8_t const *>(raw.data()), raw.size()));
        iar(cereal::make_nvp("a", i_alias), cereal::make_nvp("b", i_alias2));
    }
    REQUIRE(i_alias);
    CHECK_EQ(i_alias.get(), i_alias2.get());
    auto aliasLeaf = std::dynamic_pointer_cast<dlltest::Leaf>(i_alias);
    REQUIRE(aliasLeaf);
    CHECK_EQ(aliasLeaf->name(), "cross_dll");
}

TEST_CASE("cross_dll_non_polymorphic_class_version_fwd_only")
{
    dlltest::VersionedFwdOnly const out(123);
    std::vector<std::byte> buf;
    {
        cereal::CborOutputArchive oar(buf);
        oar(cereal::make_nvp("item", out));
    }

    dlltest::VersionedFwdOnly in;
    {
        cereal::CborInputArchive iar(buf);
        iar(cereal::make_nvp("item", in));
    }
    CHECK_EQ(in.value(), 123);
    CHECK_EQ(in.seenVersion(), 7u);
}

TEST_SUITE_END();
