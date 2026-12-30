#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <string_view>
#include <span>
#include <expected>

namespace size = polyglot::size;
namespace split = polyglot::split;

namespace
{
  using rest = polyglot::bytes<size::implicit>;
  using row_type = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, rest>, polyglot::field<2, rest>, polyglot::field<3, rest>>;
  using row_frame = polyglot::frame<polyglot::field<10, row_type>>;
}

TEST_CASE("decoder delimited splits a terminated row into positions")
{
  std::size_t calls = 0;
  polyglot::decoder decoder{row_frame{}, [&](const polyglot::frame_data<row_frame>& data)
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

  CHECK(decoder.process(ascii_bytes("12,34,56\n")) == 9);
  CHECK(calls == 1);
}

TEST_CASE("decoder delimited omits unquoted empty positions")
{
  std::size_t calls = 0;
  polyglot::decoder decoder{row_frame{}, [&](const polyglot::frame_data<row_frame>& data)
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

  CHECK(decoder.process(ascii_bytes("12,,34\n")) == 7);
  CHECK(decoder.process(ascii_bytes(",12,\n")) == 5);
  CHECK(calls == 2);
}

TEST_CASE("decoder delimited requires the declared tuple position count")
{
  polyglot::decoder decoder{row_frame{}, [](const auto&) { FAIL("a wrong position count must not deliver a frame"); }};

  CHECK(decoder.process(ascii_bytes("12,34\n")) == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(decoder.process(ascii_bytes("12,34,56,78\n")) == std::unexpected(polyglot::err::id::container_invalid_count));
  // Empty content has zero positions, which cannot satisfy three declared members.
  CHECK(decoder.process(ascii_bytes("\n")) == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("decoder delimited counts list positions including omitted ones")
{
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, split::delimited<','>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  std::size_t count = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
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

  CHECK(decoder.process(ascii_bytes("a,b,c\n")) == 6);
  CHECK(count == 3);
  CHECK(decoder.process(ascii_bytes(",a,\n")) == 4);
  CHECK(count == 3);
  CHECK(decoder.process(ascii_bytes("\n")) == 1);
  CHECK(count == 0);
  CHECK(calls == 3);

  CHECK(decoder.process(ascii_bytes("a,b,c,d,e\n")) == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(calls == 3);
}

TEST_CASE("decoder delimited requires a separator after each present child")
{
  using items_type = polyglot::list<polyglot::bytes<size::fixed<2>>, 0, 4, size::terminated<'\n'>, split::delimited<','>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) { ++calls; CHECK(data.get<10>().size() == 2); }};

  CHECK(decoder.process(ascii_bytes("ab,cd\n")) == 6);
  CHECK(calls == 1);

  // The third byte is neither a separator nor the end.
  CHECK(decoder.process(ascii_bytes("abc,de\n")) == std::unexpected(polyglot::err::id::field_invalid_separator));
  CHECK(calls == 1);

  // A known end leaves no room for the second byte.
  using bounded = polyglot::frame<polyglot::field<10, polyglot::list<polyglot::bytes<size::fixed<2>>, 0, 4, size::dynamic<1, polyglot::codec::bin::integer_le<std::uint8_t>>, split::delimited<','>>>>;
  polyglot::decoder known{bounded{}, [](const auto&) { FAIL("an incomplete element must not deliver a frame"); }};
  CHECK(known.process(ascii_bytes("\x04" "ab,c")) == std::unexpected(polyglot::err::id::field_invalid_size));
}

TEST_CASE("decoder delimited consumes a complete multi-byte separator")
{
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, split::delimited<'-', '>'>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    // A lone first separator byte is ordinary content.
    const auto items = data.get<10>();
    REQUIRE(items.size() == 2);
    CHECK(ascii_text(*items[0]).compare("a-b") == 0);
    CHECK(ascii_text(*items[1]).compare("c") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("a-b->c\n")) == 7);
  CHECK(calls == 1);
}

TEST_CASE("decoder delimited clears an omitted nested container")
{
  using inner_type = polyglot::list<rest, 1, 4, size::implicit, split::delimited<';'>>;
  using outer = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, rest>, polyglot::field<2, inner_type>>;
  using frame = polyglot::frame<polyglot::field<10, outer>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    const auto inner = data.get<10>().get<2>();
    CHECK(inner.size() == (calls == 1 ? 2 : 0));
    CHECK(inner[0].has_value() == (calls == 1));
  }};
  CHECK(decoder.process(ascii_bytes("a,b;c\n")) == 6);
  // Omission skips the inner minimum count and hides the previous frame's elements.
  CHECK(decoder.process(ascii_bytes("a,\n")) == 3);
  CHECK(calls == 2);
}

TEST_CASE("decoder delimited tuple with one position rejects empty content")
{
  using single = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, rest>>;
  using frame = polyglot::frame<polyglot::field<10, single>>;
  polyglot::decoder decoder{frame{}, [](const auto&) {}};

  CHECK(decoder.process(ascii_bytes("12\n")) == 3);
  CHECK(decoder.process(ascii_bytes("\n")) == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("decoder delimited lets a child read its own prefix first")
{
  using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
  using items_type = polyglot::list<polyglot::bytes<size::dynamic<1, u8>>, 0, 4, size::terminated<'\n'>, split::delimited<','>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::string_view expected = "AB";
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare(expected) == 0);
  }};

  CHECK(decoder.process(ascii_bytes("\x02" "AB\n")) == 4);
  CHECK(calls == 1);

  // The prefix covers one byte, and no separator follows it.
  CHECK(decoder.process(ascii_bytes("\x01" "AB\n")) == std::unexpected(polyglot::err::id::field_invalid_separator));
  CHECK(calls == 1);

  // The prefix covers the comma, so it is content.
  expected = "A,B";
  CHECK(decoder.process(ascii_bytes("\x03" "A,B\n")) == 5);
  CHECK(calls == 2);
}

TEST_CASE("decoder delimited counts a lone separator as two omitted positions")
{
  using items_type = polyglot::list<rest, 0, 4, size::terminated<'\n'>, split::delimited<','>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK_FALSE(data.get<10>()[0].has_value());
    CHECK_FALSE(data.get<10>()[1].has_value());
  }};

  CHECK(decoder.process(ascii_bytes(",\n")) == 2);
  CHECK(calls == 1);
}
