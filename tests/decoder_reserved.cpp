#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"
#include "described.hpp"

#include <cstdint>
#include <cstddef>
#include <string_view>
#include <expected>
#include <string>

namespace size = polyglot::size;
namespace split = polyglot::split;

using namespace std::string_literals;
using namespace std::string_view_literals;

// These tests are about containers without a length, before fields of a known width and a marker.
namespace
{
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;

  using rest = polyglot::bytes<size::implicit>;
  using quoted = polyglot::bytes<size::quoted<double_quote>>;
  using quotable = polyglot::bytes<size::quotable<double_quote>>;

  template<std::size_t N>
  using fixed = polyglot::bytes<size::fixed<N>>;

  // The field, four bytes such as a checksum, and the marker.
  template<typename Element, std::size_t N = 4>
  using checked = polyglot::frame<polyglot::field<1, Element>, polyglot::field<2, fixed<N>>, polyglot::stop<';'>>;

  template<typename Element, auto... Separator>
  using separated = polyglot::list<Element, 0, 4, size::implicit, split::delimited<Separator...>>;

  template<typename Element>
  using items = polyglot::list<Element, 0, 4, size::implicit, split::implicit>;

  template<typename Split, typename First, typename Second>
  using pair = polyglot::tuple<size::implicit, Split, polyglot::field<1, First>, polyglot::field<2, Second>>;
}

TEST_CASE("decoder reserved hides the marker inside quotes in every position")
{
  using row = checked<separated<quotable, ','>>;
  CHECK(parse_all<row>("a,\"x;y\"1234;") == "a|x;y|/1234");
  CHECK(parse_all<row>("\"x;y\",a1234;") == "x;y|a|/1234");
  CHECK(parse_all<row>("\";\",\"x;y;z\",\"abc;\"1234;") == ";|x;y;z|abc;|/1234");
  CHECK(parse_all<row>("ab,\";\\\";\",c1234;") == "ab|;\\\";|c|/1234");

  using required = checked<separated<quoted, ','>>;
  CHECK(parse_all<required>("\"a;b\",,\"abc;\"1234;") == "a;b|-|abc;|/1234");

  using columns = checked<pair<split::delimited<','>, quotable, quoted>>;
  CHECK(parse_all<columns>("a,\"b;c\"1234;") == "a|b;c|/1234");
  CHECK(parse_all<columns>(",\"b;c\"1234;") == "-|b;c|/1234");
}

TEST_CASE("decoder reserved ends an unquoted element at the nearest sequence")
{
  using row = checked<separated<rest, ','>>;
  CHECK(parse_all<row>("a,b1234;") == "a|b|/1234");
  CHECK(parse_all<row>("abcdef,b,cd1234;") == "abcdef|b|cd|/1234");
  CHECK(parse_all<row>("a,,b1234;") == "a|-|b|/1234");

  // The separator stands before the unit, and the marker behind the unit and the reserved bytes.
  using measured = checked<separated<pair<split::implicit, rest, fixed<1>>, ','>>;
  CHECK(parse_all<measured>("12V,3A1234;") == "12|V||3|A||/1234");

  // The marker is a part of the separator, which stands earlier.
  using lines = checked<separated<rest, '-', ';'>, 1>;
  CHECK(parse_all<lines>("a-;bx;") == "a|b|/x");
}

TEST_CASE("decoder reserved finds omitted positions")
{
  using row = checked<separated<quotable, ','>>;
  CHECK(parse_all<row>("a,1234;") == "a|-|/1234");
  CHECK(parse_all<row>(",1234;") == "-|-|/1234");
  CHECK(parse_all<row>("1234;") == "/1234");
  CHECK(parse_all<row>("\"\"1234;") == "|/1234");

  // An element that needs its quotes must be there.
  using required = checked<separated<quoted, ','>>;
  CHECK(reject<required>("\"a\",1234;") == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(reject<required>("1234;") == std::unexpected(polyglot::err::id::field_invalid_quote));

  // A tuple needs all its positions.
  using columns = checked<pair<split::delimited<','>, rest, rest>>;
  CHECK(parse_all<columns>("a,1234;") == "a|-|/1234");
  CHECK(reject<columns>("a1234;") == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(reject<columns>("1234;") == std::unexpected(polyglot::err::id::container_invalid_count));
  using sole = checked<polyglot::tuple<size::implicit, split::delimited<','>, polyglot::field<1, rest>>>;
  CHECK(parse_all<sole>("a1234;") == "a|/1234");
  CHECK(reject<sole>("1234;") == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("decoder reserved does not omit an empty member without separators")
{
  // Only a position between separators can be omitted. Here, a letter stands before the empty member.
  using entry = pair<split::implicit, fixed<1>, rest>;
  CHECK(parse_all<checked<separated<entry, ','>>>("A,B1234;") == "A|||B|||/1234");
  CHECK(parse_all<checked<separated<entry, ','>>>("Ax,B1234;") == "A|x||B|||/1234");
  CHECK(parse_all<checked<pair<split::delimited<','>, rest, entry>>>("a,B1234;") == "a|B|||/1234");

  using number = polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>;
  using numbered = checked<separated<pair<split::implicit, fixed<1>, number>, ','>>;
  CHECK(reject<numbered>("A1234;") == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(reject<numbered>("A7,B1234;") == std::unexpected(polyglot::err::id::codec_invalid_format));

  using state = polyglot::enumeration<int, size::implicit, polyglot::case_str<1, "x">, polyglot::case_str<0, "">>;
  using stated = checked<separated<pair<split::implicit, fixed<1>, state>, ','>>;
  int last = -1;
  polyglot::decoder decoder{stated{}, [&](const auto& data) { last = data.template get<1>()[1].template get<2>().value_or(-1); }};
  CHECK(decoder.process(ascii_bytes("Ax,B1234;")) == 9);
  CHECK(last == 0);
}

TEST_CASE("decoder reserved ends at a complete marker that starts a separator")
{
  // The marker alone ends the list, so the second byte of the separator is not needed.
  using single = polyglot::frame<polyglot::field<1, polyglot::list<rest, 0, 1, size::implicit, split::delimited<';', ';'>>>, polyglot::stop<';'>>;
  CHECK(parse_all<single>("ab;") == "ab|");

  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>>;
  using lines = polyglot::frame<polyglot::field<1, polyglot::list<rest, 0, 3, size::quotable<brackets>, split::delimited<'\n', ' '>>>, polyglot::stop<'\n'>>;
  CHECK(parse_all<lines>("ab\n") == "ab|");
  CHECK(parse_all<lines>("[a\n b]\n") == "a|b|");
}

TEST_CASE("decoder reserved reports an invalid value although its end may be longer")
{
  // The separator or the terminator follows, and both leave the same bytes to the value.
  using number = polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>;
  using line = polyglot::frame<polyglot::field<1, polyglot::list<number, 0, 4, size::terminated<'\r', '\n'>, split::delimited<'\r'>>>>;
  CHECK(reject<line>("x\r") == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(reject<line>("7\r") == std::unexpected(polyglot::err::id::frame_not_ready));

  // The marker would leave other bytes than the separator, so it must be complete.
  using checked_line = polyglot::frame<polyglot::field<1, polyglot::list<number, 0, 4, size::implicit, split::delimited<'\r'>>>, polyglot::field<2, fixed<1>>, polyglot::stop<'\r', '\n'>>;
  CHECK(reject<checked_line>("7x\r") == std::unexpected(polyglot::err::id::frame_not_ready));
}

TEST_CASE("decoder reserved finds no positions in a list without bytes")
{
  using state = polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">, polyglot::case_str<0, "">>;
  using states = checked<separated<state, ','>>;

  std::size_t count = 9;
  bool is_cleared = false;
  polyglot::decoder decoder{states{}, [&](const auto& data)
  {
    count = data.template get<1>().size();
    is_cleared = !data.template get<1>()[0].has_value();
  }};
  CHECK(decoder.process(ascii_bytes("1234;")) == 5);
  CHECK(count == 0);
  CHECK(is_cleared);

  CHECK(decoder.process(ascii_bytes("A1234;")) == 6);
  CHECK(count == 1);
  CHECK(!is_cleared);

  // Behind a separator, the element is there: it needs no bytes.
  int last = -1;
  polyglot::decoder pair_decoder{states{}, [&](const auto& data)
  {
    count = data.template get<1>().size();
    last = data.template get<1>()[1].value_or(-1);
  }};
  CHECK(pair_decoder.process(ascii_bytes("A,1234;")) == 7);
  CHECK(count == 2);
  CHECK(last == 0);

  // A list in the list has no elements either.
  CHECK(parse_all<checked<separated<separated<rest, ','>, '/'>>>("1234;") == "/1234");
  CHECK(parse_all<checked<separated<separated<rest, ','>, '/'>>>("a,b/c1234;") == "a|b||c||/1234");

  using required = checked<polyglot::list<state, 1, 4, size::implicit, split::delimited<','>>>;
  CHECK(reject<required>("1234;") == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("decoder reserved takes the first marker for a list without separators")
{
  using digits = polyglot::frame<polyglot::field<1, items<fixed<2>>>, polyglot::field<2, fixed<2>>, polyglot::stop<'\r', '\n'>>;
  CHECK(parse_all<digits>("0A1B7F\r\n") == "0A|1B|/7F");
  CHECK(parse_all<digits>("7F\r\n") == "/7F");
  CHECK(reject<digits>("0A17F\r\n") == std::unexpected(polyglot::err::id::field_invalid_size));

  // The marker also counts inside an element.
  std::string result;
  using records = polyglot::frame<polyglot::field<1, items<fixed<3>>>, polyglot::field<2, fixed<1>>, polyglot::stop<0>>;
  polyglot::decoder decoder{records{}, [&](const auto& data) { result = describe(data.template get<1>()) + '/' + describe(data.template get<2>()); }};
  CHECK(decoder.process(ascii_bytes("\x01\0\x02\x55\0"sv)) == 2);
  CHECK(result == "/\x01");

  using counted = polyglot::frame<polyglot::length<1, 2, 1, polyglot::codec::bin::integer_le<std::uint8_t>>, polyglot::field<1, items<fixed<3>>>, polyglot::field<2, fixed<1>>, polyglot::stop<0>>;
  CHECK(parse_all<counted>("\x04\x01\0\x02\x55\0"sv) == "\x01\0\x02|/\x55"s);
}

TEST_CASE("decoder reserved depends on the sequences that the schema chose")
{
  // The fields before the marker, and the start of these fields, may look like a marker or a separator.
  std::string result;
  using raw = checked<rest>;
  polyglot::decoder decoder{raw{}, [&](const auto& data) { result = describe(data.template get<1>()) + '/' + describe(data.template get<2>()); }};
  CHECK(decoder.process(ascii_bytes("ab12;4;")) == 5);
  CHECK(result == "/ab12");

  using row = checked<separated<quotable, ','>>;
  CHECK(reject<row>("\"a\",123;") == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(reject<row>("\"a\"x1234;") == std::unexpected(polyglot::err::id::field_invalid_stop));
}
