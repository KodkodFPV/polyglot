#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"
#include "described.hpp"

#include <cstdint>
#include <cstddef>
#include <string_view>
#include <expected>

namespace size = polyglot::size;
namespace split = polyglot::split;

using namespace std::string_view_literals;
using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

// These tests are about the end of a container in quotes.
namespace
{
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;
  using doubled_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'"'>>;
  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>>;
  using parentheses = size::quote<size::sequence<'('>, size::sequence<')'>>;

  using rest = polyglot::bytes<size::implicit>;

  template<std::size_t N>
  using fixed = polyglot::bytes<size::fixed<N>>;

  template<typename Element>
  using line = polyglot::frame<polyglot::field<1, Element>, polyglot::stop<'\n'>>;

  template<typename Element, typename Quote>
  using separated = polyglot::list<Element, 0, 4, size::quoted<Quote>, split::delimited<','>>;

  template<typename Element, typename Quote>
  using items = polyglot::list<Element, 0, 4, size::quoted<Quote>, split::implicit>;

  template<typename Quote, typename Split, typename First, typename Second>
  using pair = polyglot::tuple<size::quoted<Quote>, Split, polyglot::field<1, First>, polyglot::field<2, Second>>;
}

TEST_CASE("decoder nested reads lists in lists")
{
  using lists = line<separated<separated<rest, brackets>, brackets>>;
  CHECK(parse_all<lists>("[[1,2],[3]]\n") == "1|2||3||");
  CHECK(parse_all<lists>("[[],[1]]\n") == "|1||");
  CHECK(parse_all<lists>("[]\n").empty());
}

TEST_CASE("decoder nested hides a closing marker inside an element that ends itself")
{
  using entry = pair<parentheses, split::delimited<','>, rest, polyglot::bytes<size::quoted<double_quote>>>;
  CHECK(parse_all<line<entry>>("(2,\"a)b\")\n") == "2|a)b|");
  CHECK(parse_all<line<entry>>("(,\")\")\n") == "-|)|");

  using entries = polyglot::frame<polyglot::field<1, polyglot::list<entry, 0, 4, size::implicit, split::delimited<','>>>, polyglot::stop<'\n'>>;
  CHECK(parse_all<entries>("(2,\"a)b\"),(1,\"c\")\n") == "2|a)b||1|c||");

  CHECK(parse_all<line<items<fixed<3>, brackets>>>("[a]bcde]\n") == "a]b|cde|");
  CHECK(parse_all<line<items<polyglot::bytes<size::dynamic<1, u8>>, brackets>>>("[\x02]]\x01x]\n") == "]]|x|");
}

TEST_CASE("decoder nested keeps the escapes of the quotes around a container")
{
  using row = line<separated<rest, double_quote>>;
  CHECK(parse_all<row>("\"a\\\"b,c\"\n") == "a\\\"b|c|");
  CHECK(parse_all<row>("\"\\\",\\\\\"\n") == "\\\"|\\\\|");

  // The last member leaves two bytes, which hold an escape here.
  using padded = line<pair<double_quote, split::implicit, rest, fixed<2>>>;
  CHECK(parse_all<padded>("\"ab\\\"\"\n") == "ab|\\\"|");

  // The byte behind a marker tells whether it is an escape.
  using doubled = line<separated<rest, doubled_quote>>;
  CHECK(parse_all<doubled>("\"a\"\"b,c\"\n") == "a\"\"b|c|");
  CHECK(parse_all<doubled>("\"\"\"a\"\n") == "\"\"a|");
  CHECK(parse_all<doubled>("\"\"\n").empty());
}

TEST_CASE("decoder nested closes a tuple behind its last member although the marker is doubled")
{
  using letters = pair<doubled_quote, split::implicit, fixed<1>, fixed<1>>;
  using frame = polyglot::frame<polyglot::field<1, letters>, polyglot::field<2, polyglot::bytes<size::quoted<doubled_quote>>>, polyglot::stop<'\n'>>;
  CHECK(parse_all<frame>("\"ab\"\"cd\"\n") == "a|b|/cd");
}

TEST_CASE("decoder nested reads a quotable list with a fixed count")
{
  // Its count does not end it, so the marker is tested before each element.
  using words = polyglot::frame<polyglot::field<1, polyglot::list<fixed<2>, 2, 2, size::quotable<brackets>, split::implicit>>, polyglot::stop<';'>>;
  CHECK(parse_all<words>("abcd;") == "ab|cd|");
  CHECK(parse_all<words>("[abcd];") == "ab|cd|");
  CHECK(reject<words>(";abc;") == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("decoder nested accepts the same quotes for a quotable list and its elements")
{
  using quotable = polyglot::bytes<size::quotable<double_quote>>;
  using row = polyglot::frame<polyglot::field<1, polyglot::list<quotable, 0, 4, size::quotable<double_quote>, split::delimited<','>>>, polyglot::stop<';'>>;
  CHECK(parse_all<row>("a,\"b\";") == "a|b|");
  CHECK(parse_all<row>("\"a,b\";") == "a|b|");
}

TEST_CASE("decoder nested reports what stands in place of a closing marker")
{
  using bytes = pair<brackets, split::implicit, fixed<1>, fixed<1>>;
  CHECK(parse_all<line<bytes>>("[ab]\n") == "a|b|");
  CHECK(reject<line<bytes>>("[abc]\n") == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(reject<line<separated<fixed<1>, brackets>>>("[ab]\n") == std::unexpected(polyglot::err::id::field_invalid_separator));

  // Inside a known content, the marker may be missing.
  using known = polyglot::frame<polyglot::field<1, polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, separated<rest, brackets>>>>>;
  CHECK(parse_all<known>("\x05[a,b]") == "a|b||");
  CHECK(reject<known>("\x04[a,b") == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(reject<known>("\x01[") == std::unexpected(polyglot::err::id::field_invalid_quote));
}

TEST_CASE("decoder nested reports an invalid element before the closing marker arrives")
{
  using state = polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 'A'>>;
  CHECK(reject<line<items<state, brackets>>>("[X") == std::unexpected(polyglot::err::id::field_invalid_enum));
  CHECK(reject<line<items<state, brackets>>>("[A") == std::unexpected(polyglot::err::id::frame_not_ready));
}
