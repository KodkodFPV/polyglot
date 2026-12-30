#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"
#include "described.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <string_view>
#include <optional>
#include <expected>

namespace size = polyglot::size;
namespace split = polyglot::split;
using polyglot::optional;

using namespace std::string_view_literals;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

// These tests are about the fields that a tuple may end before.
namespace
{
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;
  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>>;

  using rest = polyglot::bytes<size::implicit>;
  using quoted = polyglot::bytes<size::quoted<double_quote>>;
  using quotable = polyglot::bytes<size::quotable<double_quote>>;
  using number = polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>;
  using text = polyglot::value<std::string_view, size::implicit, polyglot::codec::ascii::text>;

  using comma = split::delimited<','>;
  using line = size::terminated<'\n'>;

  template<typename Element, typename... Fields>
  using framed = polyglot::frame<polyglot::field<1, Element>, Fields...>;

  // One field that must be there, and two that may be absent.
  template<typename Policy, typename First = rest, typename Second = rest, typename Third = rest>
  using row = polyglot::tuple<Policy, comma, polyglot::field<1, First>, optional<polyglot::field<2, Second>>, optional<polyglot::field<3, Third>>>;

  // Nothing must be there.
  template<typename Policy, typename First = rest, typename Second = rest>
  using open_row = polyglot::tuple<Policy, comma, optional<polyglot::field<1, First>>, optional<polyglot::field<2, Second>>>;
}

TEST_CASE("decoder optional accepts fewer positions than fields")
{
  using frame = framed<row<line>>;
  CHECK(parse_all<frame>("5,abc,7\n") == "5|abc|7|");
  CHECK(parse_all<frame>("5,abc\n") == "5|abc|-|");
  CHECK(parse_all<frame>("5\n") == "5|-|-|");

  CHECK(parse_all<frame>("5,,7\n") == "5|-|7|");
  CHECK(parse_all<frame>("5,abc,\n") == "5|abc|-|");
  CHECK(parse_all<frame>("5,\n") == "5|-|-|");
  CHECK(parse_all<frame>("5,,\n") == "5|-|-|");
  CHECK(parse_all<frame>(",\n") == "-|-|-|");
  CHECK(parse_all<frame>(",abc\n") == "-|abc|-|");
}

TEST_CASE("decoder optional keeps the limits of the count")
{
  using frame = framed<row<line>>;
  CHECK(reject<frame>("\n") == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(reject<frame>("5,a,7,9\n") == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(reject<frame>("5,a,7,\n") == std::unexpected(polyglot::err::id::container_invalid_count));

  using pair = framed<polyglot::tuple<line, comma, polyglot::field<1, number>, polyglot::field<2, number>, optional<polyglot::field<3, number>>>>;
  CHECK(reject<pair>("\n") == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(reject<pair>("1\n") == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(reject<pair>("1,2,3,4\n") == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("decoder optional reads typed fields and keeps their errors")
{
  using frame = framed<row<line, number, text, number>>;

  std::size_t calls = 0;
  std::string_view input;
  auto on_frame = [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    std::array<char, 8> buffer;
    const auto fields = data.get<1>();
    CHECK(fields.get<1>() == 5);

    if (input == "5,abc,7\n")
    {
      CHECK(fields.get<2>(buffer) == "abc");
      CHECK(fields.get<3>() == 7);
    }
    else
    {
      CHECK(fields.get<2>(buffer) == std::unexpected(polyglot::err::id::field_omitted));
      CHECK(!fields.get<3>().has_value());
    }
  };

  polyglot::decoder decoder{frame{}, on_frame};
  for (const auto next : {"5,abc,7\n"sv, "5\n"sv, "5,abc,7\n"sv, "5,\n"sv})
  {
    input = next;
    CHECK(decoder.process(ascii_bytes(input)) == input.size());
  }
  CHECK(calls == 4);

  CHECK(reject<frame>("5,abc,x\n") == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(reject<frame>("x\n") == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(reject<framed<row<line, quoted>>>("\"5\"x\n") == std::unexpected(polyglot::err::id::field_invalid_separator));
}

TEST_CASE("decoder optional clears containers of an earlier frame")
{
  using list = polyglot::list<rest, 1, 4, size::quoted<brackets>, split::delimited<'|'>>;
  using point = polyglot::tuple<size::implicit, split::delimited<'/'>, polyglot::field<1, rest>, polyglot::field<2, rest>>;
  using frame = framed<polyglot::tuple<line, comma, polyglot::field<1, number>, optional<polyglot::field<2, text>>, optional<polyglot::field<3, list>>, optional<polyglot::field<4, point>>>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    std::array<char, 8> buffer;
    const auto fields = data.get<1>();

    if (++calls == 1)
    {
      CHECK(fields.get<2>(buffer) == "abc");
      CHECK(fields.get<3>().size() == 2);
      CHECK(fields.get<4>().get<2>().has_value());
    }
    else
    {
      CHECK(fields.get<2>(buffer) == std::unexpected(polyglot::err::id::field_omitted));
      CHECK(fields.get<3>().empty());
      for (std::size_t index = 0; index < 4; ++index)
        CHECK(!fields.get<3>()[index].has_value());
      CHECK(!fields.get<4>().get<1>().has_value());
      CHECK(!fields.get<4>().get<2>().has_value());
    }
  }};

  CHECK(decoder.process(ascii_bytes("5,abc,[a|b],1/2\n")) == 16);
  CHECK(decoder.process(ascii_bytes("5\n")) == 2);
  CHECK(calls == 2);
}

TEST_CASE("decoder optional does not need the quotes of an absent field")
{
  using frame = framed<row<line, rest, quoted, quoted>>;
  CHECK(parse_all<frame>("5\n") == "5|-|-|");
  CHECK(parse_all<frame>("5,\"a,b\"\n") == "5|a,b|-|");
  CHECK(parse_all<frame>("5,,\"a\n\"\n") == "5|-|a\n|");
  CHECK(reject<frame>("5,a\n") == std::unexpected(polyglot::err::id::field_invalid_quote));
}

TEST_CASE("decoder optional works at every end of a tuple")
{
  CHECK(parse_all<framed<row<size::implicit>, polyglot::stop<';'>>>("5;") == "5|-|-|");
  CHECK(parse_all<framed<row<size::implicit>, polyglot::stop<'\r', '\n'>>>("5,a\r\n") == "5|a|-|");
  CHECK(parse_all<framed<row<size::implicit>, polyglot::delimiter<'\n'>>>("5\n") == "5|-|-|");
  CHECK(parse_all<framed<row<size::terminated<'\r', '\n'>>>>("5\r\n") == "5|-|-|");
  CHECK(parse_all<framed<row<size::quoted<brackets>>>>("[5]") == "5|-|-|");
  CHECK(parse_all<framed<row<size::quotable<brackets>>, polyglot::stop<';'>>>("[5];") == "5|-|-|");
  CHECK(parse_all<framed<row<size::quotable<brackets>>, polyglot::stop<';'>>>("5;") == "5|-|-|");
  CHECK(parse_all<framed<row<size::dynamic<1, u8>>>>("\x01" "5") == "5|-|-|");
  CHECK(parse_all<framed<row<size::dynamic<1, u8>>>>("\x05" "5,abc") == "5|abc|-|");
  CHECK(parse_all<framed<row<size::fixed<1>>>>("5") == "5|-|-|");
  CHECK(parse_all<framed<row<size::fixed<3>>>>("5,,") == "5|-|-|");
  CHECK(parse_all<framed<row<size::fixed<3>>>>("567") == "567|-|-|");

  // The length stands in front, so the tuple is the second field.
  using measured = polyglot::frame<polyglot::length<1, 2, 1, u8>, polyglot::field<1, row<size::implicit>>, polyglot::field<2, polyglot::bytes<size::fixed<2>>>>;
  CHECK(parse_all<measured>("\x03" "5XY") == "5|-|-|/XY");
  CHECK(parse_all<measured>("\x05" "5,aXY") == "5|a|-|/XY");
  CHECK(reject<measured>("\x02" "XY") == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("decoder optional ends a tuple where the container around it does")
{
  using list = polyglot::list<row<size::implicit>, 0, 4, line, split::delimited<';'>>;
  CHECK(parse_all<framed<list>>("5;6,7\n") == "5|-|-||6|7|-||");
  CHECK(parse_all<framed<list>>("5,a,b;;6\n") == "5|a|b||-|-|-||6|-|-||");

  // The optional tuple is absent as a whole, or ends early itself.
  using inner = polyglot::tuple<size::implicit, split::delimited<'/'>, polyglot::field<1, rest>, optional<polyglot::field<2, rest>>>;
  using outer = framed<polyglot::tuple<line, comma, polyglot::field<1, rest>, optional<polyglot::field<2, inner>>>>;
  CHECK(parse_all<outer>("5\n") == "5|-|-||");
  CHECK(parse_all<outer>("5,a\n") == "5|a|-||");
  CHECK(parse_all<outer>("5,a/b\n") == "5|a|b||");
  CHECK(reject<outer>("5,a/b/c\n") == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("decoder optional accepts a tuple without positions")
{
  CHECK(parse_all<framed<open_row<line>>>("\n") == "-|-|");
  CHECK(parse_all<framed<open_row<size::quoted<brackets>>>>("[]") == "-|-|");
  CHECK(parse_all<framed<open_row<size::dynamic<1, u8>>>>("\0"sv) == "-|-|");

  CHECK(parse_all<framed<open_row<line>>>(",\n") == "-|-|");
  CHECK(parse_all<framed<open_row<size::quoted<brackets>>>>("[,]") == "-|-|");
  CHECK(parse_all<framed<open_row<size::dynamic<1, u8>>>>("\x01,") == "-|-|");

  // None of the rules of an absent element apply.
  CHECK(parse_all<framed<open_row<line, quoted, polyglot::bytes<size::fixed<2>>>>>("\n") == "-|-|");
  CHECK(parse_all<framed<open_row<line>>>("a\n") == "a|-|");
  CHECK(parse_all<framed<open_row<line>>>("a,b\n") == "a|b|");
  CHECK(reject<framed<open_row<line>>>("a,b,c\n") == std::unexpected(polyglot::err::id::container_invalid_count));

  using single = polyglot::tuple<line, comma, optional<polyglot::field<1, rest>>>;
  CHECK(parse_all<framed<single>>("\n") == "-|");
  CHECK(parse_all<framed<single>>("a\n") == "a|");
}

TEST_CASE("decoder optional stands in a message")
{
  using key = polyglot::field<2, polyglot::bytes<size::fixed<1>>>;
  using message = polyglot::content<polyglot::match::always, polyglot::field<1, row<size::implicit>>>;
  using frame = polyglot::frame<key, polyglot::contents<message>, polyglot::stop<'\n'>>;
  CHECK(parse_all<frame>("K5\n") == "5|-|-|/K");
  CHECK(parse_all<frame>("K5,a,b\n") == "5|a|b|/K");
}

TEST_CASE("decoder optional leaves the reserved bytes behind a tuple")
{
  // The tuple, four bytes such as a checksum, and the marker.
  using checksum = polyglot::field<2, polyglot::bytes<size::fixed<4>>>;
  using frame = framed<polyglot::tuple<size::implicit, comma, polyglot::field<1, rest>, optional<polyglot::field<2, quotable>>>, checksum, polyglot::stop<';'>>;
  CHECK(parse_all<frame>("5,abc1234;") == "5|abc|/1234");
  CHECK(parse_all<frame>("5,\"x;y\"1234;") == "5|x;y|/1234");
  CHECK(parse_all<frame>("51234;") == "5|-|/1234");
  CHECK(parse_all<frame>("5,1234;") == "5|-|/1234");
  CHECK(reject<frame>("1234;") == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(reject<frame>("5,a,b1234;") == std::unexpected(polyglot::err::id::container_invalid_count));

  using open = framed<open_row<size::implicit>, checksum, polyglot::stop<';'>>;
  CHECK(parse_all<open>("1234;") == "-|-|/1234");
  CHECK(parse_all<open>("a1234;") == "a|-|/1234");
  CHECK(parse_all<open>(",b1234;") == "-|b|/1234");

  // A first element that needs no bytes is absent as well, and not present and empty.
  using letters = polyglot::tuple<size::implicit, split::implicit, polyglot::field<1, rest>>;
  CHECK(parse_all<framed<open_row<size::implicit, letters>, checksum, polyglot::stop<';'>>>("1234;") == "-||-|/1234");
  CHECK(parse_all<framed<open_row<size::implicit, letters>, checksum, polyglot::stop<';'>>>("a1234;") == "a||-|/1234");

  using state = polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">, polyglot::case_str<0, "">>;
  using stated = framed<open_row<size::implicit, state>, checksum, polyglot::stop<';'>>;
  std::optional<int> last;
  polyglot::decoder decoder{stated{}, [&](const polyglot::frame_data<stated>& data) { last = data.get<1>().get<1>(); }};
  CHECK(decoder.process(ascii_bytes("A1234;")) == 6);
  CHECK(last == 1);
  CHECK(decoder.process(ascii_bytes("1234;")) == 5);
  CHECK(last == std::nullopt);

  // Quotes show the end of the first field, and an absent one needs none.
  using closed = framed<row<size::implicit, quoted, quoted, quoted>, checksum, polyglot::stop<';'>>;
  CHECK(parse_all<closed>("\";\"1234;") == ";|-|-|/1234");
  CHECK(parse_all<closed>("\";\",\"a\"1234;") == ";|a|-|/1234");

  // An element that needs bytes cannot be told from the reserved ones.
  CHECK(reject<framed<open_row<size::implicit, quoted, quoted>, checksum, polyglot::stop<';'>>>("1234;") == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(reject<framed<row<size::implicit, rest, quoted>, checksum, polyglot::stop<';'>>>(",1234;") == std::unexpected(polyglot::err::id::field_invalid_quote));
}
