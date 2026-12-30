#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
namespace split = polyglot::split;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using i16 = polyglot::codec::bin::integer_le<std::int16_t>;

namespace
{
  using channel = polyglot::field<1, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
  using signal = polyglot::field<2, polyglot::value<std::int16_t, size::fixed<2>, i16>>;
  using record = polyglot::tuple<size::fixed<3>, split::implicit, channel, signal>;
}

TEST_CASE("decoder list counts record bytes, not records")
{
  using records_type = polyglot::field<10, polyglot::list<record, 0, 8, size::dynamic<1, u8>, split::implicit>>;
  using frame = polyglot::frame<records_type>;

  std::size_t calls = 0;
  std::size_t records = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    records = data.get<10>().size();
  }};

  const std::array<std::uint8_t, 7> two{6, 1, 0x01, 0x02, 2, 0x03, 0x04};
  CHECK(decoder.process(two) == two.size());
  CHECK(records == 2);

  // A prefix of zero gives an empty list inside a nonempty frame.
  const std::array<std::uint8_t, 1> none{0};
  CHECK(decoder.process(none) == none.size());
  CHECK(records == 0);

  // A content length that is not a whole number of records is invalid.
  const std::array<std::uint8_t, 5> partial{4, 1, 0x01, 0x02, 2};
  CHECK(decoder.process(partial) == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(calls == 2);
}

TEST_CASE("decoder list validates its count bounds")
{
  using records_type = polyglot::field<10, polyglot::list<record, 2, 3, size::dynamic<1, u8>, split::implicit>>;
  using frame = polyglot::frame<records_type>;

  polyglot::decoder decoder{frame{}, [](const auto&) {}};

  const std::array<std::uint8_t, 7> two{6, 1, 0x01, 0x02, 2, 0x03, 0x04};
  CHECK(decoder.process(two) == two.size());

  const std::array<std::uint8_t, 4> one{3, 1, 0x01, 0x02};
  CHECK(decoder.process(one) == std::unexpected(polyglot::err::id::container_invalid_count));

  const std::array<std::uint8_t, 13> four{12, 1, 0, 0, 2, 0, 0, 3, 0, 0, 4, 0, 0};
  CHECK(decoder.process(four) == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("decoder list clears positions beyond its count")
{
  using records_type = polyglot::field<10, polyglot::list<record, 0, 4, size::dynamic<1, u8>, split::implicit>>;
  using frame = polyglot::frame<records_type>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    const auto records = data.get<10>();

    if (calls == 1)
    {
      REQUIRE(records.size() == 2);
      CHECK(records[0].get<1>() == 1);
      CHECK(records[1].get<1>() == 2);
    }
    else
    {
      REQUIRE(records.size() == 1);
      CHECK(records[0].get<1>() == 9);
      // An unreached position must not expose an earlier frame's value.
      CHECK_FALSE(records[1].get<1>().has_value());
      CHECK_FALSE(records[1].get<2>().has_value());
    }
  }};

  const std::array<std::uint8_t, 7> two{6, 1, 0x01, 0x02, 2, 0x03, 0x04};
  CHECK(decoder.process(two) == two.size());

  const std::array<std::uint8_t, 4> one{3, 9, 0x05, 0x06};
  CHECK(decoder.process(one) == one.size());
  CHECK(calls == 2);
}

TEST_CASE("decoder list divides a known content into elements")
{
  using items = polyglot::field<10, polyglot::list<polyglot::bytes<size::fixed<2>>, 1, 3, size::dynamic<1, u8>, split::implicit>>;
  using frame = polyglot::frame<items>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(data.get<10>()[1]->size() == 2);
  }};

  const std::array<std::uint8_t, 5> input{4, 'A', 'B', 'C', 'D'};
  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 1);

  const std::array<std::uint8_t, 4> partial{3, 'A', 'B', 'C'};
  CHECK(decoder.process(partial) == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(calls == 1);
}

TEST_CASE("decoder list holds at most one open element")
{
  using items = polyglot::field<10, polyglot::list<polyglot::bytes<size::implicit>, 0, 1, size::dynamic<1, u8>, split::delimited<','>>>;
  using frame = polyglot::frame<items>;

  std::size_t calls = 0;
  std::size_t count = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    count = data.get<10>().size();

    if (count == 1)
      CHECK(data.get<10>()[0]->size() == 2);
  }};

  const std::array<std::uint8_t, 3> filled{2, 'A', 'B'};
  CHECK(decoder.process(filled) == filled.size());
  CHECK(count == 1);

  // An empty region has zero positions; an exact count never invents one.
  const std::array<std::uint8_t, 1> empty{0};
  CHECK(decoder.process(empty) == empty.size());
  CHECK(count == 0);
  CHECK(calls == 2);
}

TEST_CASE("decoder list reports element errors only after its content arrives")
{
  using items = polyglot::field<10, polyglot::list<polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 'A'>>, 0, 4, size::dynamic<1, u8>, split::implicit>>;
  using frame = polyglot::frame<items>;
  polyglot::decoder decoder{frame{}, [](const auto&) { FAIL("an invalid element must not deliver a frame"); }};

  // The first element is already invalid, but the list still waits for its second byte.
  const std::array<std::uint8_t, 3> input{2, 'X', 'A'};
  CHECK(decoder.process(std::span{input}.first(2)) == std::unexpected(polyglot::err::id::frame_not_ready));
  CHECK(decoder.process(input) == std::unexpected(polyglot::err::id::field_invalid_enum));
}
