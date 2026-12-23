#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
namespace split = polyglot::split;

namespace
{
  using Rest = polyglot::Bytes<size::ToRegionEnd>;
  using Row = polyglot::Tuple<size::Terminated<'\n'>, split::Delimited<','>, polyglot::Field<1, Rest>, polyglot::Field<2, Rest>, polyglot::Field<3, Rest>>;
  using RowFrame = polyglot::Frame<polyglot::Field<10, Row>>;
}

TEST_CASE("parser Delimited splits a terminated row into positions")
{
  std::size_t calls = 0;
  polyglot::Parser parser{RowFrame{{}}, [&](const polyglot::FrameData<RowFrame>& data)
  {
    ++calls;

    const auto row = data.get<10>();

    REQUIRE(row.get<1>().has_value());
    REQUIRE(row.get<2>().has_value());
    REQUIRE(row.get<3>().has_value());
    CHECK(ascii_text(*row.get<1>()).compare("12") == 0);
    CHECK(ascii_text(*row.get<2>()).compare("34") == 0);
    CHECK(ascii_text(*row.get<3>()).compare("56") == 0);
  }};

  CHECK(parser.process(ascii_bytes("12,34,56\n")) == 9);
  CHECK(calls == 1);
}

TEST_CASE("parser Delimited omits unquoted empty positions")
{
  std::size_t calls = 0;
  polyglot::Parser parser{RowFrame{{}}, [&](const polyglot::FrameData<RowFrame>& data)
  {
    ++calls;

    const auto row = data.get<10>();

    if (calls == 1)
    {
      // A missing middle position does not shift the members around it.
      CHECK(ascii_text(*row.get<1>()).compare("12") == 0);
      CHECK_FALSE(row.get<2>().has_value());
      CHECK(ascii_text(*row.get<3>()).compare("34") == 0);
    }
    else
    {
      CHECK_FALSE(row.get<1>().has_value());
      CHECK(ascii_text(*row.get<2>()).compare("12") == 0);
      CHECK_FALSE(row.get<3>().has_value());
    }
  }};

  CHECK(parser.process(ascii_bytes("12,,34\n")) == 7);
  CHECK(parser.process(ascii_bytes(",12,\n")) == 5);
  CHECK(calls == 2);
}

TEST_CASE("parser Delimited requires the declared tuple position count")
{
  polyglot::Parser parser{RowFrame{{}}, [](const auto&) { FAIL("a wrong position count must not deliver a frame"); }};

  CHECK(parser.process(ascii_bytes("12,34\n")) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
  CHECK(parser.process(ascii_bytes("12,34,56,78\n")) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
  // Empty content has zero positions, which cannot satisfy three declared members.
  CHECK(parser.process(ascii_bytes("\n")) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
}

TEST_CASE("parser Delimited counts list positions including omitted ones")
{
  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, split::Delimited<','>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  std::size_t count = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;

    const auto items = data.get<10>();
    count = items.size();

    if (count == 3 && items[0].has_value())
    {
      CHECK(ascii_text(*items[0]).compare("a") == 0);
      CHECK(ascii_text(*items[2]).compare("c") == 0);
    }
    else if (count == 3)
    {
      // Edge separators produce omitted positions that still count.
      CHECK_FALSE(items[0].has_value());
      CHECK(ascii_text(*items[1]).compare("a") == 0);
      CHECK_FALSE(items[2].has_value());
    }
  }};

  CHECK(parser.process(ascii_bytes("a,b,c\n")) == 6);
  CHECK(count == 3);
  CHECK(parser.process(ascii_bytes(",a,\n")) == 4);
  CHECK(count == 3);
  CHECK(parser.process(ascii_bytes("\n")) == 1);
  CHECK(count == 0);
  CHECK(calls == 3);

  CHECK(parser.process(ascii_bytes("a,b,c,d,e\n")) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
  CHECK(calls == 3);
}

TEST_CASE("parser Delimited requires each present child to consume its slot")
{
  using Items = polyglot::List<polyglot::Bytes<size::Fixed<2>>, 0, 4, size::Terminated<'\n'>, split::Delimited<','>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data) { ++calls; CHECK(data.get<10>().size() == 2); }};

  CHECK(parser.process(ascii_bytes("ab,cd\n")) == 6);
  CHECK(calls == 1);

  // Three slot bytes leave one byte unused after a two-byte child.
  CHECK(parser.process(ascii_bytes("abc,de\n")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  CHECK(calls == 1);
}

TEST_CASE("parser Delimited consumes a complete multi-byte separator")
{
  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, split::Delimited<'-', '>'>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;

    // A lone first separator byte is ordinary content.
    const auto items = data.get<10>();
    REQUIRE(items.size() == 2);
    CHECK(ascii_text(*items[0]).compare("a-b") == 0);
    CHECK(ascii_text(*items[1]).compare("c") == 0);
  }};
  CHECK(parser.process(ascii_bytes("a-b->c\n")) == 7);
  CHECK(calls == 1);
}

TEST_CASE("parser Delimited clears an omitted nested container")
{
  using Inner = polyglot::List<Rest, 1, 4, size::ToRegionEnd, split::Delimited<';'>>;
  using Outer = polyglot::Tuple<size::Terminated<'\n'>, split::Delimited<','>, polyglot::Field<1, Rest>, polyglot::Field<2, Inner>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Outer>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;

    const auto inner = data.get<10>().get<2>();
    CHECK(inner.size() == (calls == 1 ? 2 : 0));
    CHECK(inner[0].has_value() == (calls == 1));
  }};
  CHECK(parser.process(ascii_bytes("a,b;c\n")) == 6);
  // Omission skips the inner minimum count and hides the previous frame's elements.
  CHECK(parser.process(ascii_bytes("a,\n")) == 3);
  CHECK(calls == 2);
}

TEST_CASE("parser Delimited tuple with one position rejects empty content")
{
  using Single = polyglot::Tuple<size::Terminated<'\n'>, split::Delimited<','>, polyglot::Field<1, Rest>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Single>>;
  polyglot::Parser parser{Frame{{}}, [](const auto&) {}};

  CHECK(parser.process(ascii_bytes("12\n")) == 3);
  CHECK(parser.process(ascii_bytes("\n")) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
}

TEST_CASE("parser Delimited splits before a child reads its own prefix")
{
  using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
  using Items = polyglot::List<polyglot::Bytes<size::Dynamic<1, U8>>, 0, 4, size::Terminated<'\n'>, split::Delimited<','>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare("AB") == 0);
  }};

  CHECK(parser.process(ascii_bytes("\x02" "AB\n")) == 4);
  CHECK(calls == 1);

  // The prefix covers one byte, so the slot keeps an unused one.
  CHECK(parser.process(ascii_bytes("\x01" "AB\n")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  // The prefix covers the comma, but the comma still ends the slot.
  CHECK(parser.process(ascii_bytes("\x03" "A,B\n")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  CHECK(calls == 1);
}

TEST_CASE("parser Delimited counts a lone separator as two omitted positions")
{
  using Items = polyglot::List<Rest, 0, 4, size::Terminated<'\n'>, split::Delimited<','>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Items>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK_FALSE(data.get<10>()[0].has_value());
    CHECK_FALSE(data.get<10>()[1].has_value());
  }};

  CHECK(parser.process(ascii_bytes(",\n")) == 2);
  CHECK(calls == 1);
}
