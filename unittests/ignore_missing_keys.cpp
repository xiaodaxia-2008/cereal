#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "common.hpp"
#include <cereal/archives/cbor.hpp>

struct InnerFields
{
    int a = 0;
    double b = 0.0;
    bool c = false;

    template <class Archive>
    void serialize(Archive &ar)
    {
        ar(cereal::make_nvp("a", a),
           cereal::make_nvp("b", b),
           cereal::make_nvp("c", c));
    }
};

struct OuterNested
{
    int id = 0;
    InnerFields inner;

    template <class Archive>
    void serialize(Archive &ar)
    {
        ar(cereal::make_nvp("id", id),
           cereal::make_nvp("inner", inner));
    }
};

struct InnerPartial
{
    int a = 0;
    bool c = false;

    template <class Archive>
    void serialize(Archive &ar)
    {
        ar(cereal::make_nvp("a", a),
           cereal::make_nvp("c", c));
    }
};

struct OuterPartial
{
    int id = 0;
    InnerPartial inner;

    template <class Archive>
    void serialize(Archive &ar)
    {
        ar(cereal::make_nvp("id", id),
           cereal::make_nvp("inner", inner));
    }
};

struct InnerExtra
{
    int a = 0;
    std::string extra = "skip_me";
    double b = 0.0;
    bool c = false;
    std::vector<int> trailing = {1, 2, 3};

    template <class Archive>
    void serialize(Archive &ar)
    {
        ar(cereal::make_nvp("a", a),
           cereal::make_nvp("extra", extra),
           cereal::make_nvp("b", b),
           cereal::make_nvp("c", c),
           cereal::make_nvp("trailing", trailing));
    }
};

struct OuterExtra
{
    int id = 0;
    InnerExtra inner;

    template <class Archive>
    void serialize(Archive &ar)
    {
        ar(cereal::make_nvp("id", id),
           cereal::make_nvp("inner", inner));
    }
};

struct TryLoadReceiver
{
    int a = -1;
    double b = -2.0;
    bool has_b = false;
    bool has_absent = false;
    int absent = 123;

    void load(cereal::CborInputArchive &ar)
    {
        CHECK(ar.tryLoad("a", a));
        has_b = ar.tryLoad("b", b);
        has_absent = ar.tryLoad("absent", absent);
    }
};

TEST_SUITE_BEGIN("ignore_missing_keys");

TEST_CASE("cbor_nested_roundtrip")
{
    std::ostringstream os;
    {
        cereal::CborOutputArchive oar(os);
        OuterNested o{7, {1, 2.5, false}};
        oar(o);
    }
    std::istringstream is(os.str());
    cereal::CborInputArchive iar(is);
    OuterNested i;
    iar(i);
    CHECK_EQ(i.id, 7);
    CHECK_EQ(i.inner.a, 1);
    CHECK_EQ(i.inner.b, doctest::Approx(2.5));
    CHECK_EQ(i.inner.c, false);
}

TEST_CASE("cbor_nested_throw_on_missing")
{
    OuterPartial o{99, {42, true}};
    std::ostringstream os;
    {
        cereal::CborOutputArchive oar(os);
        oar(o);
    }
    std::istringstream is(os.str());
    cereal::CborInputArchive iar(is);
    iar.setIgnoreMissingKeys(false);
    OuterNested data;
    CHECK_THROWS_WITH(iar(data),
                      "CBOR Parsing failed - provided NVP (b) not found");
}

TEST_CASE("cbor_nested_ignore_missing")
{
    OuterPartial o{99, {42, true}};
    std::ostringstream os;
    {
        cereal::CborOutputArchive oar(os);
        oar(o);
    }
    std::istringstream is(os.str());
    cereal::CborInputArchive iar(is);
    iar.setIgnoreMissingKeys(true);
    OuterNested data{0, {0, 9.75, false}};
    iar(data);
    CHECK_EQ(data.id, 99);
    CHECK_EQ(data.inner.a, 42);
    CHECK_EQ(data.inner.b, doctest::Approx(9.75));
    CHECK_EQ(data.inner.c, true);
}

TEST_CASE("cbor_nested_extra_keys_ignored")
{
    OuterExtra o{5, {11, "ignored", 3.5, true, {9, 8, 7}}};
    std::ostringstream os;
    {
        cereal::CborOutputArchive oar(os);
        oar(o);
    }
    std::istringstream is(os.str());
    cereal::CborInputArchive iar(is);
    OuterNested data;
    iar(data);
    CHECK_EQ(data.id, 5);
    CHECK_EQ(data.inner.a, 11);
    CHECK_EQ(data.inner.b, doctest::Approx(3.5));
    CHECK_EQ(data.inner.c, true);
}

TEST_CASE("cbor_nested_hasName_and_tryLoad")
{
    std::ostringstream os;
    {
        cereal::CborOutputArchive oar(os);
        InnerFields inner{10, 2.5, true};
        oar(cereal::make_nvp("inner", inner));
    }

    std::istringstream is(os.str());
    cereal::CborInputArchive iar(is);
    CHECK(iar.hasName("inner"));
    CHECK_FALSE(iar.hasName("nonexistent"));

    TryLoadReceiver receiver;
    iar(cereal::make_nvp("inner", receiver));
    CHECK_EQ(receiver.a, 10);
    CHECK(receiver.has_b);
    CHECK_EQ(receiver.b, doctest::Approx(2.5));
    CHECK_FALSE(receiver.has_absent);
    CHECK_EQ(receiver.absent, 123);
}

TEST_SUITE_END();
