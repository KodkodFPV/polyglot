#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/ascii_binary.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <limits>
#include <algorithm>
#include <array>
#include <string_view>
#include <span>
#include <expected>

using polyglot::codec::ascii::binary;
namespace bin = polyglot::codec::ascii::bin;

template<typename Codec, typename T>
void check_binary_value(T value, std::string_view expected)
{
  Codec codec;
  std::array<std::uint8_t, 68> bytes{};
  bytes.fill('?');
  auto output = std::span{bytes}.subspan(1, expected.size());

  REQUIRE(codec.encode(value, output) == output.size());
  CHECK(std::string_view(reinterpret_cast<const char*>(output.data()), output.size()).compare(expected) == 0);
  CHECK(codec.decode(output) == value);
  CHECK(bytes.front() == '?');
  CHECK(std::all_of(bytes.begin() + 1 + expected.size(), bytes.end(), [](std::uint8_t byte) { return byte == '?'; }));

  bytes.fill('?');
  CHECK(codec.encode(value, output.first(output.size() - 1)) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(std::all_of(bytes.begin(), bytes.end(), [](std::uint8_t byte) { return byte == '?'; }));
  CHECK(codec.encode(value, std::span{bytes}.subspan(1, expected.size() + 1)) == expected.size());
  CHECK(std::string_view(reinterpret_cast<const char*>(output.data()), output.size()).compare(expected) == 0);
  CHECK(std::all_of(bytes.begin() + 1 + expected.size(), bytes.end(), [](std::uint8_t byte) { return byte == '?'; }));
}

TEST_CASE("ASCII binary padding handles full-width digits and the padding boundary")
{
  check_binary_value<binary<std::int8_t>>(std::int8_t{-1}, "11111111");
  check_binary_value<binary<std::int8_t, bin::prefix::lower>>(std::numeric_limits<std::int8_t>::min(), "0b10000000");
  check_binary_value<binary<std::int16_t, bin::prefix::upper>>(std::numeric_limits<std::int16_t>::min(), "0B1000000000000000");
  check_binary_value<binary<std::int32_t>>(std::numeric_limits<std::int32_t>::min(), "10000000000000000000000000000000");
  check_binary_value<binary<std::int64_t, bin::prefix::lower>>(std::numeric_limits<std::int64_t>::min(), "0b1000000000000000000000000000000000000000000000000000000000000000");
  check_binary_value<binary<std::int8_t>>(std::numeric_limits<std::int8_t>::max(), "01111111");
  check_binary_value<binary<std::int16_t>>(std::numeric_limits<std::int16_t>::max(), "0111111111111111");
  check_binary_value<binary<std::int32_t>>(std::numeric_limits<std::int32_t>::max(), "01111111111111111111111111111111");
  check_binary_value<binary<std::int64_t>>(std::numeric_limits<std::int64_t>::max(), "0111111111111111111111111111111111111111111111111111111111111111");
  check_binary_value<binary<std::uint8_t, bin::prefix::upper>>(std::uint8_t{255}, "0B11111111");
  check_binary_value<binary<std::uint64_t>>(std::numeric_limits<std::uint64_t>::max(), "1111111111111111111111111111111111111111111111111111111111111111");

  using padded = binary<std::uint8_t, bin::prefix::lower>;
  check_binary_value<padded>(std::uint8_t{0}, "0b00000000");
  check_binary_value<padded>(std::uint8_t{1}, "0b00000001");
  check_binary_value<padded>(std::uint8_t{127}, "0b01111111");
  check_binary_value<padded>(std::uint8_t{128}, "0b10000000");
}

TEST_CASE("ASCII binary integer codec and prefix policies")
{
  static_assert(binary<std::uint8_t>::accepts_size(8));
  static_assert(!binary<std::uint8_t>::accepts_size(7));
  binary<std::int16_t, bin::prefix::lower> lower;
  std::array<std::uint8_t, 18> bytes{};
  REQUIRE(lower.encode(-1, bytes) == bytes.size());
  CHECK(ascii_text(bytes).compare("0b1111111111111111") == 0);
  REQUIRE(lower.encode(1, bytes) == bytes.size());
  CHECK(ascii_text(bytes).compare("0b0000000000000001") == 0);
  REQUIRE(lower.encode(-42, bytes) == bytes.size());
  CHECK(ascii_text(bytes).compare("0b1111111111010110") == 0);
  CHECK(lower.decode(bytes) == -42);
  CHECK(lower.decode(ascii_bytes("0B1111111111010110")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(lower.decode(ascii_bytes("001111111111010110")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(lower.decode(ascii_bytes("-0b111111111101011")) == std::unexpected(polyglot::err::id::codec_invalid_format));

  binary<std::int16_t, bin::prefix::upper> upper;
  REQUIRE(upper.encode(-42, bytes) == bytes.size());
  CHECK(ascii_text(bytes).compare("0B1111111111010110") == 0);
  CHECK(upper.decode(bytes) == -42);
  CHECK(upper.decode(ascii_bytes("0b1111111111010110")) == std::unexpected(polyglot::err::id::codec_invalid_format));

  binary<std::int8_t> plain;
  CHECK(plain.decode(ascii_bytes("01010010")) == 82);
  CHECK(plain.decode(ascii_bytes("10101101")) == -83);
  CHECK(plain.decode(ascii_bytes("10000000")) == std::numeric_limits<std::int8_t>::min());
  CHECK(plain.decode(ascii_bytes("11111111")) == -1);
  CHECK(plain.decode(ascii_bytes("-0000001")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(plain.decode(ascii_bytes("0b101010")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(plain.decode(ascii_bytes("00000012")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(plain.decode(ascii_bytes("0000001x")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  std::array<std::uint8_t, 8> plain_bytes{};
  REQUIRE(plain.encode(-1, plain_bytes) == plain_bytes.size());
  CHECK(ascii_text(plain_bytes).compare("11111111") == 0);
  plain_bytes.fill('X');
  REQUIRE(plain.encode(1, plain_bytes) == plain_bytes.size());
  CHECK(ascii_text(plain_bytes).compare("00000001") == 0);
  std::array<std::uint8_t, 7> narrow{};
  CHECK(plain.encode(2, narrow) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  binary<std::uint8_t> unsigned8;
  CHECK(unsigned8.decode(ascii_bytes("00001010")) == 10);
  CHECK(unsigned8.decode(ascii_bytes("10101101")) == 173);

  binary<std::int64_t> signed64;
  std::array<std::uint8_t, 64> minimum{};
  REQUIRE(signed64.encode(std::numeric_limits<std::int64_t>::min(), minimum) == minimum.size());
  CHECK(signed64.decode(minimum) == std::numeric_limits<std::int64_t>::min());

  binary<std::uint64_t> unsigned64;
  std::array<std::uint8_t, 64> maximum{};
  REQUIRE(unsigned64.encode(std::numeric_limits<std::uint64_t>::max(), maximum) == maximum.size());
  CHECK(unsigned64.decode(maximum) == std::numeric_limits<std::uint64_t>::max());
}

TEST_CASE("ASCII binary accepts any number of digits whose value fits the type")
{
  binary<std::uint8_t> unsigned8;
  CHECK(unsigned8.decode(ascii_bytes("101")) == 5);
  CHECK(unsigned8.decode(ascii_bytes("0")) == 0);
  CHECK(unsigned8.decode(ascii_bytes("000011111111")) == 255);
  CHECK(unsigned8.decode(ascii_bytes("100000000")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  binary<std::int8_t, bin::prefix::lower> signed8;
  CHECK(signed8.decode(ascii_bytes("0b101")) == 5);
  CHECK(signed8.decode(ascii_bytes("0b010000000")) == std::numeric_limits<std::int8_t>::min());
  CHECK(signed8.decode(ascii_bytes("0b100000000")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(signed8.decode(ascii_bytes("0B101")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(signed8.decode(ascii_bytes("0b")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(signed8.decode(ascii_bytes("0")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(signed8.decode({}) == std::unexpected(polyglot::err::id::codec_invalid_format));
}

TEST_CASE("ASCII binary accepts zero bytes only after the digits")
{
  binary<std::uint8_t> plain;
  CHECK(plain.decode(std::array<std::uint8_t, 4>{'1', '0', '1', 0}) == 5);
  CHECK(plain.decode(std::array<std::uint8_t, 10>{'1', '0', '0', '0', '0', '0', '0', '1', 0, 0}) == 129);
  CHECK(plain.decode(std::array<std::uint8_t, 3>{'1', 0, '1'}) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(plain.decode(std::array<std::uint8_t, 2>{0, 0}) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(binary<std::uint8_t, bin::prefix::lower>{}.decode(std::array<std::uint8_t, 3>{'0', 'b', 0}) == std::unexpected(polyglot::err::id::codec_invalid_format));
}

TEST_CASE("ASCII binary states its largest value for every width")
{
  STATIC_REQUIRE(binary<std::uint8_t>::max_value(0) == 0);
  STATIC_REQUIRE(binary<std::uint8_t>::max_value(4) == 15);
  STATIC_REQUIRE(binary<std::uint8_t>::max_value(8) == 255);
  STATIC_REQUIRE(binary<std::uint8_t>::max_value(20) == 255);
  STATIC_REQUIRE(binary<std::uint64_t>::max_value(63) == std::numeric_limits<std::uint64_t>::max() / 2);
  STATIC_REQUIRE(binary<std::uint64_t>::max_value(64) == std::numeric_limits<std::uint64_t>::max());
  // The prefix takes two of the bytes.
  STATIC_REQUIRE(binary<std::uint8_t, bin::prefix::lower>::max_value(2) == 0);
  STATIC_REQUIRE(binary<std::uint8_t, bin::prefix::lower>::max_value(6) == 15);
}
