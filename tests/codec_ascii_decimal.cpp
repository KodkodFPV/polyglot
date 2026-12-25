#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/ascii_decimal.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <limits>
#include <array>
#include <span>
#include <expected>

using polyglot::codec::ascii::decimal;

TEST_CASE("ASCII decimal integer codec")
{
  decimal<std::int64_t> signed_codec;
  std::array<std::uint8_t, 3> bytes{};
  REQUIRE(signed_codec.encode(-42, bytes) == bytes.size());
  CHECK(ascii_text(bytes).compare("-42") == 0);
  CHECK(signed_codec.decode(bytes) == -42);
  CHECK(signed_codec.decode(ascii_bytes("00042")) == 42);
  CHECK(signed_codec.decode(ascii_bytes("-9223372036854775808")) == std::numeric_limits<std::int64_t>::min());
  CHECK(signed_codec.decode(ascii_bytes("9223372036854775807")) == std::numeric_limits<std::int64_t>::max());
  CHECK(signed_codec.decode(ascii_bytes("-9223372036854775809")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(signed_codec.decode(ascii_bytes("9223372036854775808")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(signed_codec.decode(ascii_bytes("+42")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(signed_codec.decode(ascii_bytes("4 2")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(signed_codec.decode(ascii_bytes("42x")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(signed_codec.decode(ascii_bytes("-")) == std::unexpected(polyglot::err::id::codec_invalid_format));

  decimal<std::uint64_t> unsigned_codec;
  CHECK(unsigned_codec.decode(ascii_bytes("18446744073709551615")) == std::numeric_limits<std::uint64_t>::max());
  CHECK(unsigned_codec.decode(ascii_bytes("18446744073709551616")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(unsigned_codec.decode(ascii_bytes("-1")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  std::array<std::uint8_t, 1> narrow{'Z'};
  CHECK(signed_codec.encode(-42, narrow) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  std::array<std::uint8_t, 5> oversized{'?', '?', '?', '?', '?'};
  REQUIRE(signed_codec.encode(-42, oversized) == 3);
  CHECK(ascii_text(oversized).compare("-42??") == 0);
  CHECK(signed_codec.decode(std::array<std::uint8_t, 5>{'-', '4', '2', 0, 0}) == -42);
}

TEST_CASE("ASCII decimal rejects misplaced zero bytes")
{
  decimal<std::int16_t> codec;
  CHECK(codec.decode(std::array<std::uint8_t, 4>{0, 0, 0, 0}) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(codec.decode(std::array<std::uint8_t, 4>{0, 0, '4', '2'}) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(codec.decode(std::array<std::uint8_t, 4>{'4', 0, '2', 0}) == std::unexpected(polyglot::err::id::codec_invalid_character));
}

TEST_CASE("ASCII decimal encoder failure stays within the caller span")
{
  std::array<std::uint8_t, 5> guarded{'L', 'Z', 'Z', 'Z', 'R'};
  auto output = std::span{guarded}.subspan(1, 3);
  CHECK(decimal<std::int16_t>{}.encode(-1234, output) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(guarded.front() == 'L');
  CHECK(guarded.back() == 'R');
}

TEST_CASE("ASCII decimal states its largest value for every width")
{
  STATIC_REQUIRE(decimal<std::uint8_t>::max_value(0) == 0);
  STATIC_REQUIRE(decimal<std::uint8_t>::max_value(2) == 99);
  STATIC_REQUIRE(decimal<std::uint8_t>::max_value(3) == 255);
  STATIC_REQUIRE(decimal<std::uint16_t>::max_value(4) == 9999);
  STATIC_REQUIRE(decimal<std::uint16_t>::max_value(20) == 65535);
  STATIC_REQUIRE(decimal<std::uint64_t>::max_value(19) == 9999999999999999999u);
  STATIC_REQUIRE(decimal<std::uint64_t>::max_value(20) == std::numeric_limits<std::uint64_t>::max());
}
