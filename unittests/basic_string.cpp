#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "basic_string.hpp"

TEST_SUITE_BEGIN("basic_string");

TEST_CASE("cbor_string")
{
  test_string_all<cereal::CborInputArchive, cereal::CborOutputArchive>();
}

template <class IArchive, class OArchive, class Out, class In = Out>
void test_ws_in_out(Out const &o_value_with_ws)
{
  std::ostringstream os;
  {
    OArchive oar(os);
    oar(o_value_with_ws);
  }

  In i_value_with_ws{};
  std::istringstream is(os.str());
  {
    IArchive iar(is);
    iar(i_value_with_ws);
  }

  CHECK(i_value_with_ws == o_value_with_ws);
}

TEST_CASE("cbor_string_whitespace_and_special_chars")
{
  char strings[][20] = {
      "some text",
      "some text ",
      " some text",
      " some text ",
      "  ",
      "    text    ",
      " ]]> ",
      " &gt; > ]]> ",
      " < <]>] &lt; ",
      " &amp; &   "};

  for (auto const &str : strings) {
    std::string o_string = str;
    test_ws_in_out<cereal::CborInputArchive, cereal::CborOutputArchive>(
        o_string);
  }
}

TEST_CASE("cbor_char_special_chars")
{
  uint8_t chars[] = {' ', '\t', '\n', '\r', '&', '>', '<', '\'', '"', '!', '|'};
  for (uint8_t c : chars) {
    test_ws_in_out<cereal::CborInputArchive, cereal::CborOutputArchive>(c);
    test_ws_in_out<cereal::CborInputArchive, cereal::CborOutputArchive>(
        int8_t(c));
    test_ws_in_out<cereal::CborInputArchive, cereal::CborOutputArchive>(
        char(c));
  }
}

TEST_SUITE_END();
