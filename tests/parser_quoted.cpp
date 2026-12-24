#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
namespace split = polyglot::split;

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

namespace
{
  using Rest = polyglot::Bytes<size::ToRegionEnd>;
  using DoubleQuote = split::Quote<split::Sequence<'"'>, split::Sequence<'\\'>>;
  using Csv = split::Quoted<split::Delimited<','>, DoubleQuote>;

  using Items = polyglot::List<Rest, 0, 8, size::ToRegionEnd, split::Delimited<','>>;
  using Row = polyglot::Tuple<size::Terminated<'\n'>, Csv, polyglot::Field<1, Rest>, polyglot::Field<2, Items>, polyglot::Field<3, Rest>>;
  using Message = polyglot::Frame<polyglot::Start<'@'>, polyglot::Field<10, Row>>;
}

TEST_CASE("parser Quoted hides separators inside an enclosure")
{
  std::size_t calls = 0;
  polyglot::Parser parser{Message{{}, {}}, [&](const polyglot::FrameData<Message>& data)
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

TEST_CASE("parser Quoted hides separators inside an Enum case")
{
  using Name = polyglot::Field<1, polyglot::Enum<int, size::Matched, polyglot::CaseStr<1, "A">, polyglot::CaseStr<2, "A,B">>>;
  using Cell = polyglot::Tuple<size::Terminated<'\n'>, Csv, Name, polyglot::Field<2, Rest>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Cell>>;

  int expected = 0;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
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

TEST_CASE("parser Quoted reports an unclosed or misplaced enclosure")
{
  using Cell = polyglot::Tuple<size::Terminated<'\n'>, Csv, polyglot::Field<1, Rest>, polyglot::Field<2, Rest>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Cell>>;

  polyglot::Parser parser{Frame{{}}, [](const auto&) { FAIL("an invalid enclosure must not deliver a frame"); }};

  // The row terminator ends the content, so the enclosure can no longer close.
  CHECK(parser.process(ascii_bytes("\"ab\n")) == std::unexpected(polyglot::err::ID::FieldInvalidQuote));
  // A closing marker must meet a separator or the container end.
  CHECK(parser.process(ascii_bytes("\"ab\"c,d\n")) == std::unexpected(polyglot::err::ID::FieldInvalidSeparator));
}

TEST_CASE("parser Quoted fixed slots include both markers")
{
  using Slot = polyglot::Tuple<size::Fixed<5>, split::Quoted<split::Fixed<5>, DoubleQuote>, polyglot::Field<1, polyglot::Bytes<size::Fixed<3>>>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Slot>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(ascii_text(*data.get<10>().get<1>()).compare("abc") == 0);
  }};

  CHECK(parser.process(ascii_bytes("\"abc\"")) == 5);
  CHECK(calls == 1);

  // Without the markers the child cannot fill the five-byte slot.
  CHECK(parser.process(ascii_bytes("abcde")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  CHECK(calls == 1);
}

TEST_CASE("parser Quoted implicit children continue after the closing marker")
{
  using Pair = polyglot::Tuple<size::Dynamic<1, U8>, split::Quoted<split::Implicit, DoubleQuote>, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>, polyglot::Field<2, polyglot::Bytes<size::Fixed<2>>>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Pair>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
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

TEST_CASE("parser Quoted selects the longest opening marker")
{
  using Short = split::Quote<split::Sequence<'#'>>;
  using Long = split::Quote<split::Sequence<'#', '#'>>;
  using Cell = polyglot::Tuple<size::Terminated<'\n'>, split::Quoted<split::Delimited<','>, Short, Long>, polyglot::Field<1, Rest>, polyglot::Field<2, Rest>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Cell>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(ascii_text(*data.get<10>().get<1>()).compare("a,b") == 0);
    CHECK(ascii_text(*data.get<10>().get<2>()).compare("c") == 0);
  }};

  CHECK(parser.process(ascii_bytes("##a,b##,c\n")) == 10);
  CHECK(calls == 1);
}

TEST_CASE("parser Quoted recognizes multi-byte markers escapes and separators")
{
  using Binary = split::Quote<split::Sequence<0xAA, 0x55>, split::Sequence<0x7D, 0x7E>>;
  using Items = polyglot::List<Rest, 0, 4, size::Dynamic<1, U8>, split::Quoted<split::Delimited<0x0D, 0x0A>, Binary>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  // Enclosed: separator, escaped marker, one byte. Then one plain and one omitted position.
  const std::array<std::uint8_t, 17> input{16, 0xAA, 0x55, 0x0D, 0x0A, 0x7D, 0x7E, 0xAA, 0x55, 0x01, 0xAA, 0x55, 0x0D, 0x0A, 0x02, 0x0D, 0x0A};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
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

TEST_CASE("parser Quoted escape consumes its complete marker")
{
  // The marker repeats one byte, so a partly consumed escape would leave a false closing marker.
  using Repeated = split::Quote<split::Sequence<'#', '#'>, split::Sequence<'\\'>>;
  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, split::Quoted<split::Delimited<','>, Repeated>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a\\##") == 0);
  }};
  CHECK(parser.process(ascii_bytes("##a\\####\n")) == 9);
  CHECK(calls == 1);
}

TEST_CASE("parser Quoted keeps an enclosed empty position present")
{
  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, Csv>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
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
  using Pairs = polyglot::Frame<polyglot::Field<10, polyglot::List<polyglot::Bytes<size::Fixed<2>>, 0, 4, size::Terminated<'\n'>, Csv>>>;
  polyglot::Parser pairs{Pairs{{}}, [](const auto&) {}};
  CHECK(pairs.process(ascii_bytes("ab,\n")) == 4);
  CHECK(pairs.process(ascii_bytes("ab,\"\"\n")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
}

TEST_CASE("parser Quoted fixed slot must end with its closing marker")
{
  using Slot = polyglot::Tuple<size::Fixed<5>, split::Quoted<split::Fixed<5>, DoubleQuote>, polyglot::Field<1, Rest>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Slot>>;

  polyglot::Parser parser{Frame{{}}, [](const auto&) {}};
  CHECK(parser.process(ascii_bytes("\"abc\"")) == 5);
  CHECK(parser.process(ascii_bytes("\"ab\"c")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
}

TEST_CASE("parser Quoted fixed slots bound their enclosures")
{
  using Slots = polyglot::Tuple<size::Dynamic<1, U8>, split::Quoted<split::Fixed<4>, DoubleQuote>, polyglot::Field<1, Rest>, polyglot::Field<2, Rest>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Slots>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(ascii_text(*data.get<10>().get<1>()).compare("ab") == 0);
    CHECK(ascii_text(*data.get<10>().get<2>()).compare("cd") == 0);
  }};

  CHECK(parser.process(ascii_bytes("\x08\"ab\"\"cd\"")) == 9);
  CHECK(calls == 1);

  // The closing marker lies outside the first slot.
  CHECK(parser.process(ascii_bytes("\x08\"abcdef\"")) == std::unexpected(polyglot::err::ID::FieldInvalidQuote));
  // The enclosure does not fill its slot.
  CHECK(parser.process(ascii_bytes("\x08\"a\"x\"cd\"")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  // The last slot is incomplete.
  CHECK(parser.process(ascii_bytes("\x07\"ab\"\"c\"")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  CHECK(calls == 1);
}

TEST_CASE("parser Quoted treats a marker inside an unquoted element as content")
{
  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, Csv>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a\"b") == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare("c") == 0);
  }};
  CHECK(parser.process(ascii_bytes("a\"b,c\n")) == 6);
  CHECK(calls == 1);
}

TEST_CASE("parser Quoted accepts an escape equal to its marker")
{
  using Doubled = split::Quote<split::Sequence<'"'>, split::Sequence<'"'>>;
  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, split::Quoted<split::Delimited<','>, Doubled>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a\"\"b") == 0);
  }};
  CHECK(parser.process(ascii_bytes("\"a\"\"b\"\n")) == 7);
  CHECK(calls == 1);
}

TEST_CASE("parser Quoted ignores other quotes inside an enclosure")
{
  using SingleQuote = split::Quote<split::Sequence<'\''>>;
  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, split::Quoted<split::Delimited<','>, DoubleQuote, SingleQuote>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a',b") == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare("c") == 0);
  }};
  CHECK(parser.process(ascii_bytes("\"a',b\",c\n")) == 9);
  CHECK(calls == 1);
}

TEST_CASE("parser Quoted has no escape for the escape")
{
  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, Csv>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;
  polyglot::Parser parser{Frame{{}}, [](const auto&) { FAIL("an unclosed enclosure must not deliver a frame"); }};

  // The second backslash still escapes the marker, so nothing closes the enclosure.
  CHECK(parser.process(ascii_bytes("\"a\\\\\"\n")) == std::unexpected(polyglot::err::ID::FieldInvalidQuote));
}

TEST_CASE("parser Quoted counts markers in the size prefix")
{
  using Items = polyglot::List<Rest, 0, 4, size::Dynamic<1, U8>, Csv>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare("abc") == 0);
  }};
  CHECK(parser.process(ascii_bytes("\x05\"abc\"")) == 6);
  CHECK(calls == 1);
}
