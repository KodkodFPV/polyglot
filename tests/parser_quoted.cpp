#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <string_view>
#include <span>
#include <expected>

namespace size = polyglot::size;
namespace split = polyglot::split;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

namespace
{
  using rest = polyglot::bytes<size::to_region_end>;
  using double_quote = split::quote<split::sequence<'"'>, split::sequence<'"'>, split::sequence<'\\'>>;
  using csv = split::quoted<split::delimited<','>, double_quote>;

  using items_type = polyglot::list<rest, 0, 8, size::to_region_end, split::delimited<','>>;
  using row_type = polyglot::tuple<size::terminated<'\n'>, csv, polyglot::field<1, rest>, polyglot::field<2, items_type>, polyglot::field<3, rest>>;
  using message = polyglot::frame<polyglot::start<'@'>, polyglot::field<10, row_type>>;
}

TEST_CASE("parser quoted hides separators inside an enclosure")
{
  std::size_t calls = 0;
  polyglot::parser parser{message{{}, {}}, [&](const polyglot::frame_data<message>& data)
  {
    ++calls;

    const auto row = data.get<10>();

    CHECK(ascii_text(*row.get<1>()).compare("12") == 0);
    CHECK(ascii_text(*row.get<3>()).compare("34") == 0);

    // The enclosure markers are removed, and the interior splits on its own separators.
    const auto items = row.get<2>();
    REQUIRE(items.size() == 3);
    CHECK(ascii_text(*items[0]).compare("1") == 0);
    CHECK(ascii_text(*items[1]).compare("2") == 0);
    CHECK(ascii_text(*items[2]).compare("3") == 0);
  }};

  CHECK(parser.process(ascii_bytes("@12,\"1,2,3\",34\n")) == 15);
  CHECK(calls == 1);
}

TEST_CASE("parser quoted hides separators inside an enumeration case")
{
  using name = polyglot::field<1, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">, polyglot::case_str<2, "A,B">>>;
  using cell = polyglot::tuple<size::terminated<'\n'>, csv, name, polyglot::field<2, rest>>;
  using frame = polyglot::frame<polyglot::field<10, cell>>;

  int expected = 0;
  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(data.get<10>().get<1>() == expected);
  }};

  expected = 2;
  CHECK(parser.process(ascii_bytes("\"A,B\",1\n")) == 8);

  // Without the enclosure, the position ends at the separator.
  expected = 1;
  CHECK(parser.process(ascii_bytes("A,B\n")) == 4);
  CHECK(calls == 2);
}

TEST_CASE("parser quoted reports an unclosed or misplaced enclosure")
{
  using cell = polyglot::tuple<size::terminated<'\n'>, csv, polyglot::field<1, rest>, polyglot::field<2, rest>>;
  using frame = polyglot::frame<polyglot::field<10, cell>>;

  polyglot::parser parser{frame{{}}, [](const auto&) { FAIL("an invalid enclosure must not deliver a frame"); }};

  // The row terminator ends the content, so the enclosure can no longer close.
  CHECK(parser.process(ascii_bytes("\"ab\n")) == std::unexpected(polyglot::err::id::field_invalid_quote));
  // A closing marker must meet a separator or the container end.
  CHECK(parser.process(ascii_bytes("\"ab\"c,d\n")) == std::unexpected(polyglot::err::id::field_invalid_separator));
}

TEST_CASE("parser quoted fixed slots include both markers")
{
  using slot = polyglot::tuple<size::fixed<5>, split::quoted<split::fixed<5>, double_quote>, polyglot::field<1, polyglot::bytes<size::fixed<3>>>>;
  using frame = polyglot::frame<polyglot::field<10, slot>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(ascii_text(*data.get<10>().get<1>()).compare("abc") == 0);
  }};

  CHECK(parser.process(ascii_bytes("\"abc\"")) == 5);
  CHECK(calls == 1);

  // Without the markers the child cannot fill the five-byte slot.
  CHECK(parser.process(ascii_bytes("abcde")) == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(calls == 1);
}

TEST_CASE("parser quoted implicit children continue after the closing marker")
{
  using pair = polyglot::tuple<size::dynamic<1, u8>, split::quoted<split::implicit, double_quote>, polyglot::field<1, polyglot::bytes<size::fixed<2>>>, polyglot::field<2, polyglot::bytes<size::fixed<2>>>>;
  using frame = polyglot::frame<polyglot::field<10, pair>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(ascii_text(*data.get<10>().get<1>()).compare("ab") == 0);
    CHECK(ascii_text(*data.get<10>().get<2>()).compare("cd") == 0);
  }};

  // Enclosure markers count toward the container's own content size.
  const std::array<std::uint8_t, 7> input{6, '"', 'a', 'b', '"', 'c', 'd'};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);

  const std::array<std::uint8_t, 5> plain{4, 'a', 'b', 'c', 'd'};
  CHECK(parser.process(plain) == plain.size());
  CHECK(calls == 2);
}

TEST_CASE("parser quoted selects the longest opening marker")
{
  using short_type = split::quote<split::sequence<'#'>, split::sequence<'#'>>;
  using long_type = split::quote<split::sequence<'#', '#'>, split::sequence<'#', '#'>>;
  using cell = polyglot::tuple<size::terminated<'\n'>, split::quoted<split::delimited<','>, short_type, long_type>, polyglot::field<1, rest>, polyglot::field<2, rest>>;
  using frame = polyglot::frame<polyglot::field<10, cell>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(ascii_text(*data.get<10>().get<1>()).compare("a,b") == 0);
    CHECK(ascii_text(*data.get<10>().get<2>()).compare("c") == 0);
  }};

  CHECK(parser.process(ascii_bytes("##a,b##,c\n")) == 10);
  CHECK(calls == 1);
}

TEST_CASE("parser quoted recognizes multi-byte markers escapes and separators")
{
  using binary = split::quote<split::sequence<0xAA, 0x55>, split::sequence<0xAA, 0x55>, split::sequence<0x7D, 0x7E>>;
  using items_type = polyglot::list<rest, 0, 4, size::dynamic<1, u8>, split::quoted<split::delimited<0x0D, 0x0A>, binary>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  // Enclosed: separator, escaped marker, one byte. Then one plain and one omitted position.
  const std::array<std::uint8_t, 17> input{16, 0xAA, 0x55, 0x0D, 0x0A, 0x7D, 0x7E, 0xAA, 0x55, 0x01, 0xAA, 0x55, 0x0D, 0x0A, 0x02, 0x0D, 0x0A};
  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    const auto items = data.get<10>();
    REQUIRE(items.size() == 3);
    REQUIRE(items[0].has_value());
    CHECK(std::ranges::equal(*items[0], std::span{input}.subspan(3, 7)));
    REQUIRE(items[1].has_value());
    CHECK(std::ranges::equal(*items[1], std::span{input}.subspan(14, 1)));
    CHECK_FALSE(items[2].has_value());
  }};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser quoted escape consumes its complete marker")
{
  // The marker repeats one byte, so a partly consumed escape would leave a false closing marker.
  using repeated = split::quote<split::sequence<'#', '#'>, split::sequence<'#', '#'>, split::sequence<'\\'>>;
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, split::quoted<split::delimited<','>, repeated>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a\\##") == 0);
  }};
  CHECK(parser.process(ascii_bytes("##a\\####\n")) == 9);
  CHECK(calls == 1);
}

TEST_CASE("parser quoted keeps an enclosed empty position present")
{
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, csv>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    const auto items = data.get<10>();
    REQUIRE(items.size() == 2);
    REQUIRE(items[0].has_value());
    CHECK(items[0]->empty());
    CHECK_FALSE(items[1].has_value());
  }};
  CHECK(parser.process(ascii_bytes("\"\",\n")) == 4);
  CHECK(calls == 1);

  // Unlike an omitted position, a present one must satisfy its own size policy.
  using pairs_type = polyglot::frame<polyglot::field<10, polyglot::list<polyglot::bytes<size::fixed<2>>, 0, 4, size::terminated<'\n'>, csv>>>;
  polyglot::parser pairs{pairs_type{{}}, [](const auto&) {}};
  CHECK(pairs.process(ascii_bytes("ab,\n")) == 4);
  CHECK(pairs.process(ascii_bytes("ab,\"\"\n")) == std::unexpected(polyglot::err::id::field_invalid_size));
}

TEST_CASE("parser quoted tells an enclosed empty text from an omitted one")
{
  using text = polyglot::value<std::string_view, size::to_region_end, polyglot::codec::ascii::text>;
  using row = polyglot::list<text, 0, 4, size::terminated<'\n'>, csv>;
  using frame = polyglot::frame<polyglot::field<10, row>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    const auto items = data.get<10>();
    REQUIRE(items.size() == 3);
    REQUIRE(items[0].has_value());
    CHECK(items[0]->empty());
    REQUIRE(items[1].has_value());
    CHECK(items[1]->compare("a") == 0);
    CHECK_FALSE(items[2].has_value());
  }};

  CHECK(parser.process(ascii_bytes("\"\",a,\n")) == 6);
  CHECK(calls == 1);
}

TEST_CASE("parser quoted fixed slot must end with its closing marker")
{
  using slot = polyglot::tuple<size::fixed<5>, split::quoted<split::fixed<5>, double_quote>, polyglot::field<1, rest>>;
  using frame = polyglot::frame<polyglot::field<10, slot>>;

  polyglot::parser parser{frame{{}}, [](const auto&) {}};
  CHECK(parser.process(ascii_bytes("\"abc\"")) == 5);
  CHECK(parser.process(ascii_bytes("\"ab\"c")) == std::unexpected(polyglot::err::id::field_invalid_size));
}

TEST_CASE("parser quoted fixed slots bound their enclosures")
{
  using slots = polyglot::tuple<size::dynamic<1, u8>, split::quoted<split::fixed<4>, double_quote>, polyglot::field<1, rest>, polyglot::field<2, rest>>;
  using frame = polyglot::frame<polyglot::field<10, slots>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(ascii_text(*data.get<10>().get<1>()).compare("ab") == 0);
    CHECK(ascii_text(*data.get<10>().get<2>()).compare("cd") == 0);
  }};

  CHECK(parser.process(ascii_bytes("\x08\"ab\"\"cd\"")) == 9);
  CHECK(calls == 1);

  // The closing marker lies outside the first slot.
  CHECK(parser.process(ascii_bytes("\x08\"abcdef\"")) == std::unexpected(polyglot::err::id::field_invalid_quote));
  // The enclosure does not fill its slot.
  CHECK(parser.process(ascii_bytes("\x08\"a\"x\"cd\"")) == std::unexpected(polyglot::err::id::field_invalid_size));
  // The last slot is incomplete.
  CHECK(parser.process(ascii_bytes("\x07\"ab\"\"c\"")) == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(calls == 1);
}

TEST_CASE("parser quoted treats a marker inside an unquoted element as content")
{
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, csv>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a\"b") == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare("c") == 0);
  }};
  CHECK(parser.process(ascii_bytes("a\"b,c\n")) == 6);
  CHECK(calls == 1);
}

TEST_CASE("parser quoted accepts an escape equal to its marker")
{
  using doubled = split::quote<split::sequence<'"'>, split::sequence<'"'>, split::sequence<'"'>>;
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, split::quoted<split::delimited<','>, doubled>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a\"\"b") == 0);
  }};
  CHECK(parser.process(ascii_bytes("\"a\"\"b\"\n")) == 7);
  CHECK(calls == 1);
}

TEST_CASE("parser quoted ignores other quotes inside an enclosure")
{
  using single_quote = split::quote<split::sequence<'\''>, split::sequence<'\''>>;
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, split::quoted<split::delimited<','>, double_quote, single_quote>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a',b") == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare("c") == 0);
  }};
  CHECK(parser.process(ascii_bytes("\"a',b\",c\n")) == 9);
  CHECK(calls == 1);
}

TEST_CASE("parser quoted closes an enclosure after a doubled escape")
{
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, csv>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare(R"(a\\)") == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare("b") == 0);
  }};
  CHECK(parser.process(ascii_bytes("\"a\\\\\",b\n")) == 8);
  CHECK(calls == 1);

  // The third escape is not doubled, so it escapes the marker and nothing closes the enclosure.
  CHECK(parser.process(ascii_bytes("\"a\\\\\\\",b\n")) == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(calls == 1);
}

TEST_CASE("parser quoted reads a doubled escape before an escaped marker")
{
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, csv>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare(R"(a\\\"b)") == 0);
  }};
  CHECK(parser.process(ascii_bytes("\"a\\\\\\\"b\"\n")) == 9);
  CHECK(calls == 1);
}

TEST_CASE("parser quoted consumes a complete doubled multi-byte escape")
{
  using binary = split::quote<split::sequence<0xAA, 0x55>, split::sequence<0xAA, 0x55>, split::sequence<0x7D, 0x7E>>;
  using items_type = polyglot::list<rest, 0, 4, size::dynamic<1, u8>, split::quoted<split::delimited<','>, binary>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  // The escape is doubled right before the closing marker.
  const std::array<std::uint8_t, 12> input{11, 0xAA, 0x55, 0x01, 0x7D, 0x7E, 0x7D, 0x7E, 0xAA, 0x55, ',', 0x02};
  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    const auto items = data.get<10>();
    REQUIRE(items.size() == 2);
    REQUIRE(items[0].has_value());
    CHECK(std::ranges::equal(*items[0], std::span{input}.subspan(3, 5)));
    REQUIRE(items[1].has_value());
    CHECK(std::ranges::equal(*items[1], std::span{input}.subspan(11, 1)));
  }};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser quoted closes an enclosure with its own closing marker")
{
  using brackets = split::quote<split::sequence<'['>, split::sequence<']'>, split::sequence<'\\'>>;
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, split::quoted<split::delimited<','>, brackets, double_quote>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::string_view first;
  std::string_view second;
  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare(first) == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare(second) == 0);
  }};

  first = "a,b";
  second = "c";
  CHECK(parser.process(ascii_bytes("[a,b],c\n")) == 8);

  // Only the closing marker needs an escape. A nested opening marker is content, and the first closing marker ends the enclosure.
  first = R"(a[b\]c)";
  second = "d]";
  CHECK(parser.process(ascii_bytes("[a[b\\]c],\"d]\"\n")) == 14);
  CHECK(calls == 2);

  CHECK(parser.process(ascii_bytes("[a[,b\n")) == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(parser.process(ascii_bytes("[a[b]c],d\n")) == std::unexpected(polyglot::err::id::field_invalid_separator));
  CHECK(calls == 2);
}

TEST_CASE("parser quoted removes markers of different widths")
{
  using uneven = split::quote<split::sequence<'<', '<'>, split::sequence<'>'>>;
  using slots = polyglot::list<rest, 0, 2, size::terminated<'\n'>, split::quoted<split::fixed<6>, uneven>>;
  using frame = polyglot::frame<polyglot::field<10, slots>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare("abc") == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare("<abcd>") == 0);
  }};
  CHECK(parser.process(ascii_bytes("<<abc><abcd>\n")) == 13);
  CHECK(calls == 1);
}

TEST_CASE("parser quoted counts markers in the size prefix")
{
  using items_type = polyglot::list<rest, 0, 4, size::dynamic<1, u8>, csv>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare("abc") == 0);
  }};
  CHECK(parser.process(ascii_bytes("\x05\"abc\"")) == 6);
  CHECK(calls == 1);
}
