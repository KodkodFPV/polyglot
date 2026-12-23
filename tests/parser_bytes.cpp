#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

TEST_CASE("parser exposes opaque value bytes for all size policies without copying")
{
  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>, polyglot::Field<2, polyglot::Bytes<size::Dynamic<1, U8>>>, polyglot::Field<3, polyglot::Bytes<size::Terminated<','>>>, polyglot::Field<4, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Stop<'!'>>;
  const std::array<std::uint8_t, 10> input{0, 0xFF, 2, 0x80, 0, 0xFE, ',', 0, 0x81, '!'};
  const auto original = input;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    const std::array<std::size_t, 4> offsets{0, 3, 5, 7};
    const std::array<std::size_t, 4> lengths{2, 2, 1, 2};
    for (std::size_t position = 0; position < offsets.size(); ++position)
    {
      const auto bytes = position == 0 ? data.get<1>() : position == 1 ? data.get<2>() : position == 2 ? data.get<3>() : data.get<4>();
      REQUIRE(bytes.has_value());
      CHECK(bytes->data() == input.data() + offsets[position]);
      CHECK(std::ranges::equal(*bytes, std::span{input}.subspan(offsets[position], lengths[position])));
    }
    CHECK(data.get<1>()->size() == 2);
    CHECK(data.get<2>()->size() == 2);
    CHECK(data.get<3>()->size() == 1);
    CHECK(data.get<4>()->size() == 2);
  }};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
  CHECK(input == original);
}

TEST_CASE("parser delivers populated empty Bytes for variable size policies")
{
  using Frame = polyglot::Frame<polyglot::Field<2, polyglot::Bytes<size::Dynamic<1, U8>>>, polyglot::Field<3, polyglot::Bytes<size::Terminated<','>>>, polyglot::Field<4, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Stop<'!'>>;
  const std::array<std::uint8_t, 3> input{0, ',', '!'};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    for (std::size_t position = 0; position < 3; ++position)
    {
      const auto bytes = position == 0 ? data.get<2>() : position == 1 ? data.get<3>() : data.get<4>();
      REQUIRE(bytes.has_value());
      CHECK(bytes->empty());
    }
    CHECK(data.get<2>()->empty());
    CHECK(data.get<3>()->empty());
    CHECK(data.get<4>()->empty());
  }};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser uses the first local terminator and consumes a separate frame delimiter")
{
  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Terminated<','>>>, polyglot::Delimiter<','>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<1>()->size() == 1);
    CHECK(data.get<1>()->front() == 'A');
  }};
  const std::array<std::uint8_t, 5> input{'A', ',', ',', 'B', ','};
  CHECK(parser.process(std::span{input}.first(2)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  CHECK(calls == 0);
  CHECK(parser.process(input) == 3);
  CHECK(calls == 1);
}

TEST_CASE("parser ends a terminated field at a match across its join")
{
  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Terminated<'a', 'b', 'a'>>>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<1>().has_value());
    CHECK(data.get<1>()->empty());
  }};

  // The value "ab" and its terminator form an earlier terminator at offset zero.
  const std::array<std::uint8_t, 5> input{'a', 'b', 'a', 'b', 'a'};
  CHECK(parser.process(input) == 3);
  CHECK(calls == 1);
}
