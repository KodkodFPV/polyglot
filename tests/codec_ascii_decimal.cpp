#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/ascii_decimal.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <limits>
#include <array>
#include <span>
#include <expected>

using polyglot::codec::ascii::Decimal;

TEST_CASE("ASCII decimal integer codec")
{
  Decimal<std::int64_t> signed_codec;
  std::array<std::uint8_t, 3> bytes{};
  REQUIRE_FALSE(signed_codec.encode(-42, bytes).has_value());
  CHECK(ascii_text(bytes).compare("-42") == 0);
  CHECK(signed_codec.decode(bytes) == -42);
  CHECK(signed_codec.decode(ascii_bytes("00042")) == 42);
  CHECK(signed_codec.decode(ascii_bytes("-9223372036854775808")) == std::numeric_limits<std::int64_t>::min());
  CHECK(signed_codec.decode(ascii_bytes("9223372036854775807")) == std::numeric_limits<std::int64_t>::max());
  CHECK(signed_codec.decode(ascii_bytes("-9223372036854775809")) == std::unexpected(polyglot::err::ID::CodecValueOutOfRange));
  CHECK(signed_codec.decode(ascii_bytes("9223372036854775808")) == std::unexpected(polyglot::err::ID::CodecValueOutOfRange));
  CHECK(signed_codec.decode(ascii_bytes("+42")) == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  CHECK(signed_codec.decode(ascii_bytes("4 2")) == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  CHECK(signed_codec.decode(ascii_bytes("42x")) == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  CHECK(signed_codec.decode(ascii_bytes("-")) == std::unexpected(polyglot::err::ID::CodecInvalidFormat));

  Decimal<std::uint64_t> unsigned_codec;
  CHECK(unsigned_codec.decode(ascii_bytes("18446744073709551615")) == std::numeric_limits<std::uint64_t>::max());
  CHECK(unsigned_codec.decode(ascii_bytes("18446744073709551616")) == std::unexpected(polyglot::err::ID::CodecValueOutOfRange));
  CHECK(unsigned_codec.decode(ascii_bytes("-1")) == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  std::array<std::uint8_t, 1> narrow{'Z'};
  CHECK(signed_codec.encode(-42, narrow) == polyglot::err::ID::CodecValueOutOfRange);
  std::array<std::uint8_t, 5> oversized{};
  REQUIRE_FALSE(signed_codec.encode(-42, oversized).has_value());
  CHECK((oversized == std::array<std::uint8_t, 5>{'-', '4', '2', 0, 0}));
  CHECK(signed_codec.decode(oversized) == -42);
}

TEST_CASE("ASCII decimal rejects misplaced zero bytes")
{
  Decimal<std::int16_t> codec;
  CHECK(codec.decode(std::array<std::uint8_t, 4>{0, 0, 0, 0}) == std::unexpected(polyglot::err::ID::CodecInvalidFormat));
  CHECK(codec.decode(std::array<std::uint8_t, 4>{0, 0, '4', '2'}) == std::unexpected(polyglot::err::ID::CodecInvalidFormat));
  CHECK(codec.decode(std::array<std::uint8_t, 4>{'4', 0, '2', 0}) == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
}

TEST_CASE("ASCII decimal encoder failure stays within the caller span")
{
  std::array<std::uint8_t, 5> guarded{'L', 'Z', 'Z', 'Z', 'R'};
  auto output = std::span{guarded}.subspan(1, 3);
  CHECK(Decimal<std::int16_t>{}.encode(-1234, output) == polyglot::err::ID::CodecValueOutOfRange);
  CHECK(guarded.front() == 'L');
  CHECK(guarded.back() == 'R');
}

TEST_CASE("ASCII decimal encoder accepts an exact span inside a buffer")
{
  std::array<std::uint8_t, 4> exact{'L', 'Z', 'Z', 'R'};
  REQUIRE_FALSE(Decimal<std::int16_t>{}.encode(42, std::span{exact}.subspan(1, 2)).has_value());
  CHECK(ascii_text(exact).compare("L42R") == 0);
}

TEST_CASE("ASCII decimal states its largest value for every width")
{
  STATIC_REQUIRE(Decimal<std::uint8_t>::max_value(0) == 0);
  STATIC_REQUIRE(Decimal<std::uint8_t>::max_value(2) == 99);
  STATIC_REQUIRE(Decimal<std::uint8_t>::max_value(3) == 255);
  STATIC_REQUIRE(Decimal<std::uint16_t>::max_value(4) == 9999);
  STATIC_REQUIRE(Decimal<std::uint16_t>::max_value(20) == 65535);
  STATIC_REQUIRE(Decimal<std::uint64_t>::max_value(19) == 9999999999999999999u);
  STATIC_REQUIRE(Decimal<std::uint64_t>::max_value(20) == std::numeric_limits<std::uint64_t>::max());
}
