#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

TEST_CASE("parser delivers a validated frame once to its registered callback")
{
  using Frame = polyglot::Frame<polyglot::Start<2>, polyglot::Field<7, polyglot::Bytes<size::Fixed<2>>>, polyglot::Field<8, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, polyglot::Stop<3>>;
  const std::array<std::uint8_t, 5> input{2, 0x41, 0x42, 9, 3};
  std::size_t calls = 0;

  polyglot::Parser parser{Frame{{}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get<7>().value().data() == input.data() + 1);
    CHECK(data.get<7>().value().size() == 2);
    CHECK(data.get<8>().value() == 9);
    return 42;
  }};

  REQUIRE(parser.ok());
  CHECK(parser.process(std::span{input}.first(4)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  CHECK(calls == 0);
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);

  auto invalid = input;
  invalid.back() = 4;
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidStop));
  CHECK(calls == 1);

  CHECK(parser.process(input) == input.size());
  CHECK(calls == 2);
}

TEST_CASE("parser resets its state before invoking the callback")
{
  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Fixed<1>>>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const auto& data)
  {
    ++calls;
    CHECK(data.template get<1>().value().front() == calls);
    if (calls == 1)
      throw 7;
  }};

  const std::array<std::uint8_t, 1> first{1};
  const std::array<std::uint8_t, 1> second{2};
  REQUIRE(parser.ok());
  CHECK_THROWS_AS(parser.process(first), int);
  CHECK(parser.process(second) == second.size());
  CHECK(calls == 2);
}

TEST_CASE("parser delivers only after length and checksum validation")
{
  using Frame = polyglot::Frame<polyglot::Start<2>, polyglot::Length<2, 2, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>, polyglot::Checksum<std::uint8_t, 1, 2, 2, U8, checksum8>, polyglot::Stop<3>>;
  const std::array<std::uint8_t, 6> valid{2, 2, 'A', 'B', 0x83, 3};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}}, [&](const auto&) { ++calls; }};
  REQUIRE(parser.ok());

  auto invalid = valid;
  SECTION("wrong length")
  {
    invalid[1] = 1;
    CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  }
  SECTION("wrong checksum")
  {
    invalid[4] = 0x82;
    CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
  }
  CHECK(calls == 0);
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 1);
}

TEST_CASE("parser maps length and checksum decode failures to field errors")
{
  using Decimal = polyglot::codec::ascii::Decimal<std::uint8_t>;
  std::size_t calls = 0;
  SECTION("length codec failure")
  {
    using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, Decimal>, polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>>;
    polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};
    REQUIRE(parser.ok());
    const std::array<std::uint8_t, 1> invalid{'x'};
    const std::array<std::uint8_t, 2> valid{'1', 7};
    CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
    CHECK(calls == 0);
    CHECK(parser.process(valid) == valid.size());
  }
  SECTION("checksum codec failure")
  {
    using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Fixed<1>>>, polyglot::Checksum<std::uint8_t, 1, 0, 0, Decimal, checksum8>>;
    polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};
    REQUIRE(parser.ok());
    const std::array<std::uint8_t, 2> invalid{7, 'x'};
    const std::array<std::uint8_t, 2> valid{7, '7'};
    CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
    CHECK(calls == 0);
    CHECK(parser.process(valid) == valid.size());
  }
  CHECK(calls == 1);
}

TEST_CASE("parser delivers Value and ToRegionEnd Bytes after validating the payload checksum")
{
  using Frame = polyglot::Frame<polyglot::Start<0x02>, polyglot::Length<3, 3, 1, U8>, polyglot::Field<1, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, polyglot::Field<2, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Checksum<std::uint8_t, 1, 3, 3, U8, checksum8>, polyglot::Stop<0x03>>;

  const std::array<std::uint8_t, 7> bytes{0x02, 0x02, 0x05, 0x41, 0x42, 0x83, 0x03};

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get<1>().value() == 5);
    CHECK(data.get<2>().value().data() == bytes.data() + 3);
    CHECK(data.get<2>().value().size() == 2);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(bytes) == bytes.size());
  CHECK(calls == 1);
}
