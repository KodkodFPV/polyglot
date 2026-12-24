#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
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

TEST_CASE("parser tuple parses implicit members in wire order")
{
  using channel = polyglot::field<1, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
  using signal = polyglot::field<2, polyglot::value<std::int16_t, size::fixed<2>, i16>>;
  using record = polyglot::tuple<size::fixed<3>, split::implicit, channel, signal>;
  using frame = polyglot::frame<polyglot::field<10, record>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(data.get<10>().get<1>() == 7);
    CHECK(data.get<10>().get<2>() == 513);
  }};

  const std::array<std::uint8_t, 3> input{7, 0x01, 0x02};
  for (std::size_t count = 0; count < input.size(); ++count)
  {
    CAPTURE(count);
    CHECK(parser.process(std::span{input}.first(count)) == std::unexpected(polyglot::err::id::frame_not_ready));
  }
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser tuple reserves a fixed suffix after an implicit to_region_end element")
{
  using body = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, polyglot::bytes<size::to_region_end>>, polyglot::field<2, polyglot::value<std::uint8_t, size::fixed<1>, u8>>>;
  using frame = polyglot::frame<polyglot::field<10, body>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(data.get<10>().get<2>() == 0x55);
  }};

  const std::array<std::uint8_t, 4> payload{3, 'A', 'B', 0x55};
  CHECK(parser.process(payload) == payload.size());
  CHECK(calls == 1);

  // An empty to_region_end element stays valid while the suffix still fits.
  const std::array<std::uint8_t, 2> empty_remainder{1, 0x55};
  CHECK(parser.process(empty_remainder) == empty_remainder.size());
  CHECK(calls == 2);

  // The content cannot hold the reserved suffix at all.
  const std::array<std::uint8_t, 1> too_short{0};
  CHECK(parser.process(too_short) == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(calls == 2);
}

TEST_CASE("parser tuple must exhaust its content")
{
  using body = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, polyglot::bytes<size::fixed<2>>>>;
  using frame = polyglot::frame<polyglot::field<10, body>>;

  polyglot::parser parser{frame{{}}, [](const auto&) {}};

  const std::array<std::uint8_t, 3> exact{2, 'A', 'B'};
  CHECK(parser.process(exact) == exact.size());

  const std::array<std::uint8_t, 4> trailing{3, 'A', 'B', 'C'};
  CHECK(parser.process(trailing) == std::unexpected(polyglot::err::id::field_invalid_size));
}

TEST_CASE("parser tuple nests containers and keeps local IDs")
{
  using inner = polyglot::tuple<size::fixed<2>, split::implicit, polyglot::field<1, polyglot::bytes<size::fixed<2>>>>;
  using outer = polyglot::tuple<size::fixed<3>, split::implicit, polyglot::field<1, inner>, polyglot::field<2, polyglot::value<std::uint8_t, size::fixed<1>, u8>>>;
  using frame = polyglot::frame<polyglot::field<1, outer>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<1>().get<1>().get<1>().has_value());
    CHECK(data.get<1>().get<1>().get<1>()->size() == 2);
    CHECK(data.get<1>().get<2>() == 9);
  }};

  const std::array<std::uint8_t, 3> input{'A', 'B', 9};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser tuple fixed slots must be consumed completely")
{
  using slots = polyglot::tuple<size::dynamic<1, u8>, split::fixed<2>, polyglot::field<1, polyglot::bytes<size::fixed<2>>>, polyglot::field<2, polyglot::bytes<size::dynamic<1, u8>>>>;
  using frame = polyglot::frame<polyglot::field<10, slots>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(data.get<10>().get<1>()->size() == 2);
    CHECK(data.get<10>().get<2>()->size() == 1);
  }};

  // The second slot holds a one-byte prefix and its single value byte.
  const std::array<std::uint8_t, 5> input{4, 'A', 'B', 1, 'C'};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);

  // A prefix of zero leaves one slot byte unused.
  const std::array<std::uint8_t, 5> unused{4, 'A', 'B', 0, 'C'};
  CHECK(parser.process(unused) == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(calls == 1);

  // The content must divide into complete slots.
  const std::array<std::uint8_t, 4> partial{3, 'A', 'B', 1};
  CHECK(parser.process(partial) == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(calls == 1);
}
