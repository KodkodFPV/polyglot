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

namespace
{
  using Channel = polyglot::Field<1, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>;
  using Signal = polyglot::Field<2, polyglot::Value<std::int16_t, size::Fixed<2>, I16>>;
  using Record = polyglot::Tuple<size::Fixed<3>, split::Implicit, Channel, Signal>;
}

TEST_CASE("parser List counts record bytes, not records")
{
  using Records = polyglot::Field<10, polyglot::List<Record, 0, 8, size::Dynamic<1, U8>, split::Implicit>>;
  using Frame = polyglot::Frame<Records>;

  std::size_t calls = 0;
  std::size_t records = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    records = data.get<10>().size();
  }};

  const std::array<std::uint8_t, 7> two{6, 1, 0x01, 0x02, 2, 0x03, 0x04};
  CHECK(parser.process(two) == two.size());
  CHECK(records == 2);

  // A prefix of zero gives an empty list inside a nonempty frame.
  const std::array<std::uint8_t, 1> none{0};
  CHECK(parser.process(none) == none.size());
  CHECK(records == 0);

  // A content length that is not a whole number of records is invalid.
  const std::array<std::uint8_t, 5> partial{4, 1, 0x01, 0x02, 2};
  CHECK(parser.process(partial) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  CHECK(calls == 2);
}

TEST_CASE("parser List validates its count bounds")
{
  using Records = polyglot::Field<10, polyglot::List<Record, 2, 3, size::Dynamic<1, U8>, split::Implicit>>;
  using Frame = polyglot::Frame<Records>;

  polyglot::Parser parser{Frame{{}}, [](const auto&) {}};

  const std::array<std::uint8_t, 7> two{6, 1, 0x01, 0x02, 2, 0x03, 0x04};
  CHECK(parser.process(two) == two.size());

  const std::array<std::uint8_t, 4> one{3, 1, 0x01, 0x02};
  CHECK(parser.process(one) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));

  const std::array<std::uint8_t, 13> four{12, 1, 0, 0, 2, 0, 0, 3, 0, 0, 4, 0, 0};
  CHECK(parser.process(four) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
}

TEST_CASE("parser List clears positions beyond its count")
{
  using Records = polyglot::Field<10, polyglot::List<Record, 0, 4, size::Dynamic<1, U8>, split::Implicit>>;
  using Frame = polyglot::Frame<Records>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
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
  CHECK(parser.process(two) == two.size());

  const std::array<std::uint8_t, 4> one{3, 9, 0x05, 0x06};
  CHECK(parser.process(one) == one.size());
  CHECK(calls == 2);
}

TEST_CASE("parser List fills exact fixed slots")
{
  using Items = polyglot::Field<10, polyglot::List<polyglot::Bytes<size::Fixed<2>>, 1, 3, size::Dynamic<1, U8>, split::Fixed<2>>>;
  using Frame = polyglot::Frame<Items>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(data.get<10>()[1]->size() == 2);
  }};

  const std::array<std::uint8_t, 5> input{4, 'A', 'B', 'C', 'D'};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);

  const std::array<std::uint8_t, 4> partial{3, 'A', 'B', 'C'};
  CHECK(parser.process(partial) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  CHECK(calls == 1);
}

TEST_CASE("parser List repeats a ToRegionEnd element only once")
{
  using Items = polyglot::Field<10, polyglot::List<polyglot::Bytes<size::ToRegionEnd>, 0, 1, size::Dynamic<1, U8>, split::Implicit>>;
  using Frame = polyglot::Frame<Items>;

  std::size_t calls = 0;
  std::size_t count = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    count = data.get<10>().size();

    if (count == 1)
      CHECK(data.get<10>()[0]->size() == 2);
  }};

  const std::array<std::uint8_t, 3> filled{2, 'A', 'B'};
  CHECK(parser.process(filled) == filled.size());
  CHECK(count == 1);

  // An empty region has zero positions; an exact count never invents one.
  const std::array<std::uint8_t, 1> empty{0};
  CHECK(parser.process(empty) == empty.size());
  CHECK(count == 0);
  CHECK(calls == 2);
}

TEST_CASE("parser List reports capacity overflow")
{
  using Items = polyglot::Field<10, polyglot::List<polyglot::Bytes<size::Fixed<1>>, 0, 2, size::Dynamic<1, U8>, split::Implicit>>;
  using Frame = polyglot::Frame<Items>;

  polyglot::Parser parser{Frame{{}}, [](const auto&) {}};

  const std::array<std::uint8_t, 3> full{2, 'A', 'B'};
  CHECK(parser.process(full) == full.size());

  const std::array<std::uint8_t, 4> overflow{3, 'A', 'B', 'C'};
  CHECK(parser.process(overflow) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
}

TEST_CASE("parser List validates its count bounds for fixed slots")
{
  using Items = polyglot::Field<10, polyglot::List<polyglot::Bytes<size::Fixed<2>>, 2, 3, size::Dynamic<1, U8>, split::Fixed<2>>>;
  using Frame = polyglot::Frame<Items>;

  polyglot::Parser parser{Frame{{}}, [](const auto&) {}};

  const std::array<std::uint8_t, 5> two{4, 'A', 'B', 'C', 'D'};
  CHECK(parser.process(two) == two.size());
  const std::array<std::uint8_t, 3> one{2, 'A', 'B'};
  CHECK(parser.process(one) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
  const std::array<std::uint8_t, 9> four{8, 1, 2, 3, 4, 5, 6, 7, 8};
  CHECK(parser.process(four) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
}
