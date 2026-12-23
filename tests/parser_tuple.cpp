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

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
using I16 = polyglot::codec::bin::IntegerLE<std::int16_t>;

TEST_CASE("parser Tuple parses implicit members in wire order")
{
  using Channel = polyglot::Field<1, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>;
  using Signal = polyglot::Field<2, polyglot::Value<std::int16_t, size::Fixed<2>, I16>>;
  using Record = polyglot::Tuple<size::Fixed<3>, split::Implicit, Channel, Signal>;
  using Frame = polyglot::Frame<polyglot::Field<10, Record>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get<10>().get<1>() == 7);
    CHECK(data.get<10>().get<2>() == 513);
  }};

  const std::array<std::uint8_t, 3> input{7, 0x01, 0x02};
  for (std::size_t count = 0; count < input.size(); ++count)
  {
    CAPTURE(count);
    CHECK(parser.process(std::span{input}.first(count)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  }
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser Tuple reserves a fixed suffix after an implicit ToRegionEnd element")
{
  using Body = polyglot::Tuple<size::Dynamic<1, U8>, split::Implicit, polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Field<2, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Body>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get<10>().get<2>() == 0x55);
  }};

  const std::array<std::uint8_t, 4> payload{3, 'A', 'B', 0x55};
  CHECK(parser.process(payload) == payload.size());
  CHECK(calls == 1);

  // An empty ToRegionEnd element stays valid while the suffix still fits.
  const std::array<std::uint8_t, 2> empty_remainder{1, 0x55};
  CHECK(parser.process(empty_remainder) == empty_remainder.size());
  CHECK(calls == 2);

  // The content cannot hold the reserved suffix at all.
  const std::array<std::uint8_t, 1> too_short{0};
  CHECK(parser.process(too_short) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  CHECK(calls == 2);
}

TEST_CASE("parser Tuple must exhaust its content")
{
  using Body = polyglot::Tuple<size::Dynamic<1, U8>, split::Implicit, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Body>>;

  polyglot::Parser parser{Frame{{}}, [](const auto&) {}};

  const std::array<std::uint8_t, 3> exact{2, 'A', 'B'};
  CHECK(parser.process(exact) == exact.size());

  const std::array<std::uint8_t, 4> trailing{3, 'A', 'B', 'C'};
  CHECK(parser.process(trailing) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
}

TEST_CASE("parser Tuple nests containers and keeps local IDs")
{
  using Inner = polyglot::Tuple<size::Fixed<2>, split::Implicit, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>>;
  using Outer = polyglot::Tuple<size::Fixed<3>, split::Implicit, polyglot::Field<1, Inner>, polyglot::Field<2, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>>;
  using Frame = polyglot::Frame<polyglot::Field<1, Outer>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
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

TEST_CASE("parser Tuple fixed slots must be consumed completely")
{
  using Slots = polyglot::Tuple<size::Dynamic<1, U8>, split::Fixed<2>, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>, polyglot::Field<2, polyglot::Bytes<size::Dynamic<1, U8>>>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Slots>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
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
  CHECK(parser.process(unused) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  CHECK(calls == 1);

  // The content must divide into complete slots.
  const std::array<std::uint8_t, 4> partial{3, 'A', 'B', 1};
  CHECK(parser.process(partial) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  CHECK(calls == 1);
}
