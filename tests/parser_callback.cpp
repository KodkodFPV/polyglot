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

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

TEST_CASE("parser delivers a validated frame once to its registered callback")
{
  using Frame = polyglot::schema::Frame<field::Start<2>, field::Bytes<7, size::Fixed<2>>, field::Value<std::uint8_t, 7, size::Fixed<1>, U8>, field::Stop<3>>;
  const std::array<std::uint8_t, 5> input{2, 0x41, 0x42, 9, 3};
  std::size_t calls = 0;

  polyglot::Parser parser{Frame{{}, {}, {}, {}}, [&](const polyglot::schema::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get_bytes<7>().data() == input.data() + 1);
    CHECK(data.get_bytes<7>().size() == 2);
    CHECK(data.get_value<7>() == 9);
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
  using Frame = polyglot::schema::Frame<field::Bytes<1, size::Fixed<1>>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const auto& data)
  {
    ++calls;
    CHECK(data.template get_bytes<1>().front() == calls);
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
  using Frame = polyglot::schema::Frame<field::Start<2>, field::Length<2, 2, 1, U8>, field::Bytes<1, size::Fixed<2>>, field::Checksum<2, 2, 1, std::uint8_t, U8, checksum8>, field::Stop<3>>;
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
    using Frame = polyglot::schema::Frame<field::Length<1, 1, 1, Decimal>, field::Bytes<1, size::Remaining>>;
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
    using Frame = polyglot::schema::Frame<field::Bytes<1, size::Fixed<1>>, field::Checksum<0, 0, 1, std::uint8_t, Decimal, checksum8>>;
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

TEST_CASE("parser delivers Value and Remaining Bytes after validating the payload checksum")
{
  using Frame = polyglot::schema::Frame<field::Start<0x02>, field::Length<3, 3, 1, U8>, field::Value<std::uint8_t, 1, size::Fixed<1>, U8>, field::Bytes<2, size::Remaining>, field::Checksum<3, 3, 1, std::uint8_t, U8, checksum8>, field::Stop<0x03>>;

  const std::array<std::uint8_t, 7> bytes{0x02, 0x02, 0x05, 0x41, 0x42, 0x83, 0x03};

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}, {}}, [&](const polyglot::schema::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get_value<1>() == 5);
    CHECK(data.get_bytes<2>().data() == bytes.data() + 3);
    CHECK(data.get_bytes<2>().size() == 2);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(bytes) == bytes.size());
  CHECK(calls == 1);
}
