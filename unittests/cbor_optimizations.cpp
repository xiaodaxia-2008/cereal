#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cereal/fwd.hpp>

// Declare class using ONLY <cereal/fwd.hpp> (no template, no cbor.hpp include).
class ConcreteFwdType
{
public:
    ConcreteFwdType() = default;
    ConcreteFwdType(int id, std::string label)
        : m_id(id), m_label(std::move(label))
    {
    }

    void save(cereal::CborOutputArchive &ar) const;
    void load(cereal::CborInputArchive &ar);

    int id() const { return m_id; }
    std::string const &label() const { return m_label; }

private:
    int m_id = 0;
    std::string m_label;
};

#include <cereal/archives/cbor.hpp>
#include <cereal/types/string.hpp>
#include <cereal/types/vector.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <sstream>
#include <string>
#include <vector>

void ConcreteFwdType::save(cereal::CborOutputArchive &ar) const
{
    ar(cereal::make_nvp("id", m_id), cereal::make_nvp("label", m_label));
}

void ConcreteFwdType::load(cereal::CborInputArchive &ar)
{
    ar(cereal::make_nvp("id", m_id), cereal::make_nvp("label", m_label));
}

struct CursorTestStruct
{
    int first = 0;
    int second = 0;
    int third = 0;
    int fourth = 0;

    void save(cereal::CborOutputArchive &ar) const
    {
        ar(cereal::make_nvp("first", first),
           cereal::make_nvp("second", second),
           cereal::make_nvp("third", third),
           cereal::make_nvp("fourth", fourth));
    }

    void load(cereal::CborInputArchive &ar)
    {
        // In-order first, then out-of-order (triggers lazy index mid-map),
        // then unnamed read right after indexed lookup.
        ar(cereal::make_nvp("first", first),
           cereal::make_nvp("third", third),
           fourth);
        // Out-of-order back to "second"
        ar(cereal::make_nvp("second", second));
    }
};

struct EmptyKeyStruct
{
    int val = 0;
    std::string tag;

    void save(cereal::CborOutputArchive &ar) const
    {
        ar(cereal::make_nvp("", val), cereal::make_nvp("tag", tag));
    }

    void load(cereal::CborInputArchive &ar)
    {
        ar(cereal::make_nvp("", val), cereal::make_nvp("tag", tag));
    }
};

TEST_SUITE_BEGIN("cbor_optimizations");

TEST_CASE("no_trailing_zero_padding_in_stream")
{
    // A single integer wrapped in root map:
    // 0xBF (indef map) | "value0" (0x66 + 6 bytes) | 42 (0x18 0x2A) | 0xFF
    // Exact encoded length = 1 + 7 + 2 + 1 = 11 bytes.
    std::ostringstream os(std::ios::binary);
    {
        cereal::CborOutputArchive oar(os);
        int x = 42;
        oar(x);
    }
    std::string const bytes = os.str();
    REQUIRE_EQ(bytes.size(), 11u);
    CHECK_EQ(static_cast<std::uint8_t>(bytes.front()), 0xBFu);
    CHECK_EQ(static_cast<std::uint8_t>(bytes.back()), 0xFFu);
}

TEST_CASE("large_payload_geometric_growth_exact_length")
{
    std::vector<std::uint8_t> payload(200 * 1024);
    for (std::size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<std::uint8_t>((i * 31u + 7u) & 0xFFu);
    }

    std::vector<std::byte> buf;
    {
        cereal::CborOutputArchive oar(buf);
        oar(cereal::make_nvp("blob",
                             cereal::binary_data(payload.data(),
                                                 payload.size())));
    }
    REQUIRE_FALSE(buf.empty());
    CHECK_EQ(static_cast<std::uint8_t>(buf.back()), 0xFFu);

    std::vector<std::uint8_t> loaded(payload.size());
    {
        cereal::CborInputArchive iar{std::span<std::byte const>(buf)};
        iar(cereal::make_nvp("blob",
                             cereal::binary_data(loaded.data(),
                                                 loaded.size())));
    }
    CHECK_EQ(loaded, payload);

    // Also test std::span<const std::uint8_t> constructor.
    std::vector<std::uint8_t> loaded2(payload.size());
    std::span<std::uint8_t const> u8span(
        reinterpret_cast<std::uint8_t const *>(buf.data()), buf.size());
    {
        cereal::CborInputArchive iar(u8span);
        iar(cereal::make_nvp("blob",
                             cereal::binary_data(loaded2.data(),
                                                 loaded2.size())));
    }
    CHECK_EQ(loaded2, payload);
}

TEST_CASE("concrete_fwd_only_non_template_serialization")
{
    std::vector<std::byte> buf;
    {
        cereal::CborOutputArchive oar(buf);
        ConcreteFwdType out(77, "forward_decl");
        oar(cereal::make_nvp("item", out));
    }

    ConcreteFwdType in;
    {
        cereal::CborInputArchive iar(buf);
        iar(cereal::make_nvp("item", in));
    }
    CHECK_EQ(in.id(), 77);
    CHECK_EQ(in.label(), "forward_decl");
}

TEST_CASE("cursor_inorder_to_out_of_order_and_empty_key")
{
    std::vector<std::byte> buf;
    {
        cereal::CborOutputArchive oar(buf);
        CursorTestStruct c{10, 20, 30, 40};
        EmptyKeyStruct e{99, "empty_key_ok"};
        oar(cereal::make_nvp("cursor", c), cereal::make_nvp("empty", e));
    }

    CursorTestStruct cin;
    EmptyKeyStruct ein;
    {
        cereal::CborInputArchive iar(buf);
        iar(cereal::make_nvp("cursor", cin), cereal::make_nvp("empty", ein));
    }
    CHECK_EQ(cin.first, 10);
    CHECK_EQ(cin.second, 20);
    CHECK_EQ(cin.third, 30);
    CHECK_EQ(cin.fourth, 40);
    CHECK_EQ(ein.val, 99);
    CHECK_EQ(ein.tag, "empty_key_ok");
}

TEST_CASE("integer_extremes_and_float32_encoding")
{
    std::int64_t const o_min = std::numeric_limits<std::int64_t>::min();
    std::int64_t const o_max = std::numeric_limits<std::int64_t>::max();
    std::uint64_t const o_umax = std::numeric_limits<std::uint64_t>::max();
    float const o_f = 1.5f;

    std::vector<std::byte> buf;
    {
        cereal::CborOutputArchive oar(buf);
        oar(cereal::make_nvp("min", o_min),
            cereal::make_nvp("max", o_max),
            cereal::make_nvp("umax", o_umax),
            cereal::make_nvp("f", o_f));
    }

    // Verify float32 header byte 0xFA is emitted for float.
    bool found_f32_tag = false;
    for (std::byte b : buf) {
        if (static_cast<std::uint8_t>(b) == 0xFAu) {
            found_f32_tag = true;
            break;
        }
    }
    CHECK(found_f32_tag);

    std::int64_t i_min = 0, i_max = 0;
    std::uint64_t i_umax = 0;
    float i_f = 0.0f;
    {
        cereal::CborInputArchive iar(buf);
        iar(cereal::make_nvp("min", i_min),
            cereal::make_nvp("max", i_max),
            cereal::make_nvp("umax", i_umax),
            cereal::make_nvp("f", i_f));
    }
    CHECK_EQ(i_min, o_min);
    CHECK_EQ(i_max, o_max);
    CHECK_EQ(i_umax, o_umax);
    CHECK_EQ(i_f, o_f);
}

TEST_CASE("handcrafted_indefinite_cbor_and_tags")
{
    // Definite map of 3 items:
    //   "s": tag(1) indefinite tstr ("hi" + "!")
    //   "b": indefinite bstr ({0xAA} + {0xBB, 0xCC})
    //   "a": indefinite array ([1, 2])
    std::vector<std::uint8_t> raw = {
        0xA3,                         // map(3)
        0x61, 's',                    // "s"
        0xC1,                         // semantic tag 1
        0x7F,                         // indefinite tstr
        0x62, 'h', 'i',               // "hi"
        0x61, '!',                    // "!"
        0xFF,                         // break
        0x61, 'b',                    // "b"
        0x5F,                         // indefinite bstr
        0x41, 0xAA,                   // {0xAA}
        0x42, 0xBB, 0xCC,             // {0xBB, 0xCC}
        0xFF,                         // break
        0x61, 'a',                    // "a"
        0x9F, 0x01, 0x02, 0xFF        // [1, 2]
    };

    std::string s;
    std::uint8_t blob[3]{};
    {
        cereal::CborInputArchive iar(raw);
        iar(cereal::make_nvp("s", s));
        iar(cereal::make_nvp("b", cereal::binary_data(blob, sizeof(blob))));
        // Read array using raw startNode/finishNode
        iar.setNextName("a");
        iar.startNode();
        cereal::size_type count = 0;
        iar.loadSize(count);
        CHECK_EQ(count, 2u);
        int v1 = 0, v2 = 0;
        iar(v1, v2);
        CHECK_EQ(v1, 1);
        CHECK_EQ(v2, 2);
        iar.finishNode();
    }
    CHECK_EQ(s, "hi!");
    CHECK_EQ(blob[0], 0xAA);
    CHECK_EQ(blob[1], 0xBB);
    CHECK_EQ(blob[2], 0xCC);
}

TEST_CASE("legacy_0x1f_break_codes_and_encoder_emits_0xff")
{
    // Legacy FiberArt CBOR archive format: indefinite map, nested indefinite
    // array, nested indefinite map, indefinite bstr/tstr terminated with 0x1F,
    // plus trailing NUL padding bytes.
    std::vector<std::uint8_t> legacy = {
        0xBF,                               // root indefinite map
        0x61, 'm',                          // "m": {"x": 7, "y": 8}
        0xBF, 0x61, 'x', 0x07, 0x61, 'y', 0x08, 0x1F,
        0x61, 'a',                          // "a": [10, 20, 30]
        0x9F, 0x0A, 0x14, 0x18, 0x1E, 0x1F,
        0x61, 's',                          // "s": "ok"
        0x7F, 0x61, 'o', 0x61, 'k', 0x1F,
        0x61, 'b',                          // "b": {0x11, 0x22}
        0x5F, 0x41, 0x11, 0x41, 0x22, 0x1F,
        0x64, 's', 'k', 'i', 'p',           // unread nested indef map/array
        0xBF, 0x61, 'z', 0x9F, 0x01, 0x02, 0x1F, 0x1F,
        0x1F,                               // end root map
        0x00, 0x00, 0x00, 0x00              // trailing NUL padding
    };

    // Out-of-order read exercises ensureIndexed, hasName, skipCborItem,
    // skipRemainingChild, and loadSize on 0x1F-terminated containers.
    {
        cereal::CborInputArchive iar(legacy);
        CHECK(iar.hasName("b"));
        CHECK(iar.hasName("a"));
        CHECK_FALSE(iar.hasName("missing"));

        std::uint8_t blob[2]{};
        iar(cereal::make_nvp("b", cereal::binary_data(blob, sizeof(blob))));
        CHECK_EQ(blob[0], 0x11);
        CHECK_EQ(blob[1], 0x22);

        std::string s;
        iar(cereal::make_nvp("s", s));
        CHECK_EQ(s, "ok");

        iar.setNextName("a");
        iar.startNode();
        cereal::size_type count = 0;
        iar.loadSize(count);
        CHECK_EQ(count, 3u);
        int first = 0;
        iar(first);
        CHECK_EQ(first, 10);
        // Leave remaining elements unread to exercise skipRemainingChild.
        iar.finishNode();

        iar.setNextName("m");
        iar.startNode();
        int x = 0;
        iar(cereal::make_nvp("x", x));
        CHECK_EQ(x, 7);
        // Leave "y" unread to exercise skipRemainingChild on indefinite map.
        iar.finishNode();
    }

    // Encoder must emit RFC 8949 standard 0xFF (never 0x1F) and no trailing NUL.
    std::vector<std::byte> encoded;
    {
        cereal::CborOutputArchive oar(encoded);
        std::vector<int> vals{1, 2, 3};
        oar(cereal::make_nvp("vals", vals));
    }
    REQUIRE_FALSE(encoded.empty());
    CHECK_EQ(static_cast<std::uint8_t>(encoded.back()), 0xFFu);
    CHECK_NE(static_cast<std::uint8_t>(encoded.back()), 0x1Fu);
    for (std::byte b : encoded) {
        CHECK_NE(static_cast<std::uint8_t>(b), 0x1Fu);
    }
}

TEST_SUITE_END();
