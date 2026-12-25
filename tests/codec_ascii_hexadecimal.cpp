#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/ascii_hexadecimal.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <limits>
#include <algorithm>
#include <array>
#include <string_view>
#include <span>
#include <expected>

using polyglot::codec::ascii::hexadecimal;
namespace hex = polyglot::codec::ascii::hex;

TEST_CASE("ASCII hexadecimal integer codec and prefix policies")
{
  hexadecimal<std::int16_t, hex::prefix::lower> lower;
  std::array<std::uint8_t, 7> bytes{'?', '?', '?', '?', '?', '?', '?'};
  REQUIRE(lower.encode(-42, bytes) == 5);
  CHECK(ascii_text(bytes).compare("-0x2A??") == 0);
  CHECK(lower.decode(ascii_bytes("-0x2A")) == -42);
  CHECK(lower.decode(ascii_bytes("0xA")) == 10);
  CHECK(lower.decode(ascii_bytes("-0xA")) == -10);
  CHECK(lower.decode(ascii_bytes("-0x002a")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(lower.decode(ascii_bytes("-0X002a")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(lower.decode(ascii_bytes("-002A")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  std::array<std::uint8_t, 7> positive{'?', '?', '?', '?', '?', '?', '?'};
  REQUIRE(lower.encode(42, positive) == 4);
  CHECK(ascii_text(positive).compare("0x2A???") == 0);
  CHECK(lower.decode(std::span<const std::uint8_t>{positive}.first(4)) == 42);

  hexadecimal<std::int16_t, hex::prefix::upper> upper;
  bytes.fill('?');
  REQUIRE(upper.encode(-42, bytes) == 5);
  CHECK(ascii_text(bytes).compare("-0X2A??") == 0);
  CHECK(upper.decode(ascii_bytes("-0X002a")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(upper.decode(ascii_bytes("0XA")) == 10);
  CHECK(upper.decode(ascii_bytes("-0x002a")) == std::unexpected(polyglot::err::id::codec_invalid_format));

  hexadecimal<std::int16_t, hex::prefix::lower, hex::letter_case::mixed> mixed;
  bytes.fill('?');
  REQUIRE(mixed.encode(-42, bytes) == 5);
  CHECK(ascii_text(bytes).compare("-0x2a??") == 0);
  CHECK(mixed.decode(ascii_bytes("-0x002a")) == -42);
  CHECK(mixed.decode(ascii_bytes("-0x002A")) == -42);
  CHECK(mixed.decode(ascii_bytes("-0X002A")) == std::unexpected(polyglot::err::id::codec_invalid_format));

  hexadecimal<std::int8_t> plain;
  CHECK(plain.decode(ascii_bytes("-80")) == std::numeric_limits<std::int8_t>::min());
  CHECK(plain.decode(ascii_bytes("80")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(plain.decode(ascii_bytes("0x7F")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(plain.decode(ascii_bytes("GG")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(plain.decode(ascii_bytes("2AG")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(plain.decode(ascii_bytes("+2A")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(plain.decode(ascii_bytes("-")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  std::array<std::uint8_t, 2> narrow{'Z', 'Z'};
  CHECK(lower.encode(1, narrow) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  hexadecimal<std::int64_t> signed64;
  std::array<std::uint8_t, 17> minimum{};
  REQUIRE(signed64.encode(std::numeric_limits<std::int64_t>::min(), minimum) == minimum.size());
  CHECK(ascii_text(minimum).compare("-8000000000000000") == 0);
  CHECK(signed64.decode(minimum) == std::numeric_limits<std::int64_t>::min());
  CHECK(signed64.decode(ascii_bytes("8000000000000000")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  hexadecimal<std::int64_t, hex::prefix::lower> signed64_prefixed;
  CHECK(signed64_prefixed.decode(ascii_bytes("-0x8000000000000000")) == std::numeric_limits<std::int64_t>::min());
  CHECK(signed64_prefixed.decode(ascii_bytes("0x8000000000000000")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(signed64.decode(ascii_bytes("000000000000000000")) == 0);
}

TEST_CASE("ASCII hexadecimal prefix and letter case are independent")
{
  constexpr std::uint32_t value = 0xAABBCCDD;
  std::array<std::uint8_t, 10> prefixed{};
  std::array<std::uint8_t, 8> plain{};

  hexadecimal<std::uint32_t, hex::prefix::lower, hex::letter_case::upper> lower_upper;
  REQUIRE(lower_upper.encode(value, prefixed) == prefixed.size());
  CHECK(ascii_text(prefixed).compare("0xAABBCCDD") == 0);
  CHECK(lower_upper.decode(prefixed) == value);

  hexadecimal<std::uint32_t, hex::prefix::upper, hex::letter_case::upper> upper_upper;
  REQUIRE(upper_upper.encode(value, prefixed) == prefixed.size());
  CHECK(ascii_text(prefixed).compare("0XAABBCCDD") == 0);
  CHECK(upper_upper.decode(prefixed) == value);

  hexadecimal<std::uint32_t, hex::prefix::lower, hex::letter_case::lower> lower_lower;
  REQUIRE(lower_lower.encode(value, prefixed) == prefixed.size());
  CHECK(ascii_text(prefixed).compare("0xaabbccdd") == 0);
  CHECK(lower_lower.decode(prefixed) == value);
  CHECK(lower_lower.decode(ascii_bytes("0xAABBCCDD")) == std::unexpected(polyglot::err::id::codec_invalid_character));

  hexadecimal<std::uint32_t, hex::prefix::upper, hex::letter_case::lower> upper_lower;
  REQUIRE(upper_lower.encode(value, prefixed) == prefixed.size());
  CHECK(ascii_text(prefixed).compare("0Xaabbccdd") == 0);
  CHECK(upper_lower.decode(prefixed) == value);

  hexadecimal<std::uint32_t, hex::prefix::none, hex::letter_case::upper> none_upper;
  REQUIRE(none_upper.encode(value, plain) == plain.size());
  CHECK(ascii_text(plain).compare("AABBCCDD") == 0);
  CHECK(none_upper.decode(plain) == value);

  hexadecimal<std::uint32_t, hex::prefix::none, hex::letter_case::lower> none_lower;
  REQUIRE(none_lower.encode(value, plain) == plain.size());
  CHECK(ascii_text(plain).compare("aabbccdd") == 0);
  CHECK(none_lower.decode(plain) == value);

  hexadecimal<std::uint32_t, hex::prefix::lower, hex::letter_case::mixed> mixed_lower_prefix;
  REQUIRE(mixed_lower_prefix.encode(value, prefixed) == prefixed.size());
  CHECK(ascii_text(prefixed).compare("0xaabbccdd") == 0);
  CHECK(mixed_lower_prefix.decode(ascii_bytes("0xAABBCCDD")) == value);
  CHECK(mixed_lower_prefix.decode(ascii_bytes("0XAABBCCDD")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(mixed_lower_prefix.decode(plain) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(mixed_lower_prefix.encode(value, plain) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  std::array<std::uint8_t, 4> unpadded{'?', '?', '?', '?'};
  REQUIRE(hexadecimal<std::uint8_t>{}.encode(0x2a, unpadded) == 2);
  CHECK((unpadded == std::array<std::uint8_t, 4>{'2', 'A', '?', '?'}));

  using padded_type = hexadecimal<std::int16_t, hex::prefix::none, hex::letter_case::upper, 5>;
  std::array<std::uint8_t, 5> padded{};
  REQUIRE(padded_type{}.encode(-42, padded) == padded.size());
  CHECK((padded == std::array<std::uint8_t, 5>{'-', '0', '0', '2', 'A'}));
  CHECK(padded_type{}.decode(padded) == -42);

  using prefixed_padded_type = hexadecimal<std::int8_t, hex::prefix::lower, hex::letter_case::upper, 5>;
  std::array<std::uint8_t, 5> prefixed_padded{};
  REQUIRE(prefixed_padded_type{}.encode(-1, prefixed_padded) == prefixed_padded.size());
  CHECK((prefixed_padded == std::array<std::uint8_t, 5>{'-', '0', 'x', '0', '1'}));
  CHECK(prefixed_padded_type{}.decode(prefixed_padded) == -1);
}

template<typename Codec, typename T>
void check_hex_value(T value, std::string_view expected)
{
  Codec codec;
  std::array<std::uint8_t, 32> bytes{};
  bytes.fill('?');

  REQUIRE(codec.encode(value, std::span{bytes}.first(expected.size())) == expected.size());
  CHECK(std::string_view(reinterpret_cast<const char*>(bytes.data()), expected.size()).compare(expected) == 0);
  CHECK(codec.decode(ascii_bytes(expected)) == value);
  CHECK(std::all_of(bytes.begin() + expected.size(), bytes.end(), [](std::uint8_t byte) { return byte == '?'; }));

  bytes.fill('?');
  CHECK(codec.encode(value, std::span{bytes}.first(expected.size() - 1)) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(std::all_of(bytes.begin(), bytes.end(), [](std::uint8_t byte) { return byte == '?'; }));

  REQUIRE(codec.encode(value, bytes) == expected.size());
  CHECK(std::string_view(reinterpret_cast<const char*>(bytes.data()), expected.size()).compare(expected) == 0);
  CHECK(std::all_of(bytes.begin() + expected.size(), bytes.end(), [](std::uint8_t byte) { return byte == '?'; }));
}

TEST_CASE("ASCII hexadecimal values and capacities at integer limits")
{
  check_hex_value<hexadecimal<std::int8_t>>(std::numeric_limits<std::int8_t>::min(), "-80");
  check_hex_value<hexadecimal<std::int8_t>>(std::numeric_limits<std::int8_t>::max(), "7F");
  check_hex_value<hexadecimal<std::int16_t>>(std::numeric_limits<std::int16_t>::min(), "-8000");
  check_hex_value<hexadecimal<std::int16_t>>(std::numeric_limits<std::int16_t>::max(), "7FFF");
  check_hex_value<hexadecimal<std::int32_t>>(std::numeric_limits<std::int32_t>::min(), "-80000000");
  check_hex_value<hexadecimal<std::int32_t>>(std::numeric_limits<std::int32_t>::max(), "7FFFFFFF");
  check_hex_value<hexadecimal<std::int64_t, hex::prefix::lower>>(std::numeric_limits<std::int64_t>::min(), "-0x8000000000000000");
  check_hex_value<hexadecimal<std::int64_t, hex::prefix::lower>>(std::numeric_limits<std::int64_t>::max(), "0x7FFFFFFFFFFFFFFF");
  check_hex_value<hexadecimal<std::uint8_t>>(std::numeric_limits<std::uint8_t>::max(), "FF");
  check_hex_value<hexadecimal<std::uint16_t>>(std::numeric_limits<std::uint16_t>::max(), "FFFF");
  check_hex_value<hexadecimal<std::uint32_t>>(std::numeric_limits<std::uint32_t>::max(), "FFFFFFFF");
  check_hex_value<hexadecimal<std::uint64_t, hex::prefix::upper>>(std::numeric_limits<std::uint64_t>::max(), "0XFFFFFFFFFFFFFFFF");
  check_hex_value<hexadecimal<std::uint8_t>>(std::uint8_t{0}, "0");
  check_hex_value<hexadecimal<std::uint8_t, hex::prefix::lower>>(std::uint8_t{0}, "0x0");
}

TEST_CASE("ASCII hexadecimal format, range and remaining policy combinations")
{
  hexadecimal<std::int8_t, hex::prefix::lower> signed_lower;
  CHECK(signed_lower.decode(ascii_bytes("")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(signed_lower.decode(ascii_bytes("-")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(signed_lower.decode(ascii_bytes("0x")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(signed_lower.decode(ascii_bytes("-0x")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(signed_lower.decode(ascii_bytes("-0X1")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(signed_lower.decode(ascii_bytes("0x80")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(signed_lower.decode(ascii_bytes("-0x81")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(signed_lower.decode(ascii_bytes("0x1g")) == std::unexpected(polyglot::err::id::codec_invalid_character));

  hexadecimal<std::int64_t, hex::prefix::lower> signed64;
  CHECK(signed64.decode(ascii_bytes("0x8000000000000000")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(signed64.decode(ascii_bytes("-0x8000000000000001")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  hexadecimal<std::uint8_t, hex::prefix::upper> unsigned_upper;
  CHECK(unsigned_upper.decode(ascii_bytes("-0X1")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(unsigned_upper.decode(ascii_bytes("0X100")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  hexadecimal<std::uint64_t, hex::prefix::upper> unsigned64;
  CHECK(unsigned64.decode(ascii_bytes("0X10000000000000000")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  hexadecimal<std::uint8_t, hex::prefix::upper, hex::letter_case::mixed> upper_mixed;
  check_hex_value<decltype(upper_mixed)>(std::uint8_t{0xab}, "0Xab");
  CHECK(upper_mixed.decode(ascii_bytes("0XAB")) == 0xab);
  CHECK(upper_mixed.decode(ascii_bytes("0xAB")) == std::unexpected(polyglot::err::id::codec_invalid_format));

  hexadecimal<std::uint8_t, hex::prefix::none, hex::letter_case::mixed> none_mixed;
  check_hex_value<decltype(none_mixed)>(std::uint8_t{0xab}, "ab");
  CHECK(none_mixed.decode(ascii_bytes("aB")) == 0xab);
  CHECK(none_mixed.decode(ascii_bytes("0xab")) == std::unexpected(polyglot::err::id::codec_invalid_character));
}

TEST_CASE("ASCII hexadecimal accepts any number of leading zeros")
{
  hexadecimal<std::int64_t, hex::prefix::lower> codec;
  CHECK(codec.decode(ascii_bytes("0x00000000000000001")) == 1);
  CHECK(codec.decode(ascii_bytes("-0x0000000000000001")) == -1);
  CHECK(codec.decode(ascii_bytes("0x000000000000000001")) == 1);
  CHECK(codec.decode(ascii_bytes("-0x00000000000000001")) == -1);
  CHECK(codec.decode(ascii_bytes("-0x0000000000000000000000008000000000000000")) == std::numeric_limits<std::int64_t>::min());
  CHECK(codec.decode(ascii_bytes("-0x0")) == 0);
  CHECK(hexadecimal<std::uint64_t, hex::prefix::lower>{}.decode(ascii_bytes("0x10000000000000000")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(hexadecimal<std::int8_t>{}.decode(ascii_bytes("-0000000000000000000080")) == std::numeric_limits<std::int8_t>::min());
}

TEST_CASE("ASCII hexadecimal accepts zero bytes only after the digits")
{
  hexadecimal<std::int8_t, hex::prefix::lower> prefixed;
  CHECK(prefixed.decode(std::array<std::uint8_t, 4>{'0', 'x', '1', 0}) == 1);
  CHECK(prefixed.decode(std::array<std::uint8_t, 7>{'-', '0', 'x', '8', '0', 0, 0}) == std::numeric_limits<std::int8_t>::min());
  CHECK(prefixed.decode(std::array<std::uint8_t, 3>{'0', 'x', 0}) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(prefixed.decode(std::array<std::uint8_t, 4>{'-', '0', 'x', 0}) == std::unexpected(polyglot::err::id::codec_invalid_format));

  hexadecimal<std::int8_t> plain;
  CHECK(plain.decode(std::array<std::uint8_t, 3>{'2', 'A', 0}) == 42);
  CHECK(plain.decode(std::array<std::uint8_t, 3>{'1', 0, '2'}) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(plain.decode(std::array<std::uint8_t, 2>{0, 0}) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(plain.decode(std::array<std::uint8_t, 2>{'-', 0}) == std::unexpected(polyglot::err::id::codec_invalid_format));
}

TEST_CASE("ASCII hexadecimal rejects the first values outside every signed type")
{
  constexpr auto out_of_range = std::unexpected(polyglot::err::id::codec_value_out_of_range);
  CHECK(hexadecimal<std::int8_t>{}.decode(ascii_bytes("80")) == out_of_range);
  CHECK(hexadecimal<std::int8_t>{}.decode(ascii_bytes("-81")) == out_of_range);
  CHECK(hexadecimal<std::int16_t>{}.decode(ascii_bytes("8000")) == out_of_range);
  CHECK(hexadecimal<std::int16_t>{}.decode(ascii_bytes("-8001")) == out_of_range);
  CHECK(hexadecimal<std::int32_t>{}.decode(ascii_bytes("80000000")) == out_of_range);
  CHECK(hexadecimal<std::int32_t>{}.decode(ascii_bytes("-80000001")) == out_of_range);
  CHECK(hexadecimal<std::int64_t>{}.decode(ascii_bytes("8000000000000000")) == out_of_range);
  CHECK(hexadecimal<std::int64_t>{}.decode(ascii_bytes("-8000000000000001")) == out_of_range);
  CHECK(hexadecimal<std::int64_t>{}.decode(ascii_bytes("-10000000000000000")) == out_of_range);
}

TEST_CASE("ASCII hexadecimal width handles full-width digits and the padding boundary")
{
  using plain_type = hexadecimal<std::uint16_t, hex::prefix::none, hex::letter_case::upper, 4>;
  check_hex_value<plain_type>(std::uint16_t{0xFFFF}, "FFFF");
  check_hex_value<plain_type>(std::uint16_t{0x0FFF}, "0FFF");
  check_hex_value<hexadecimal<std::uint8_t, hex::prefix::none, hex::letter_case::upper, 2>>(std::uint8_t{0xFF}, "FF");
  check_hex_value<hexadecimal<std::uint16_t, hex::prefix::lower, hex::letter_case::upper, 6>>(std::uint16_t{0xFFFF}, "0xFFFF");
  check_hex_value<hexadecimal<std::uint32_t, hex::prefix::upper, hex::letter_case::lower, 10>>(std::uint32_t{0xFFFFFFFF}, "0Xffffffff");
  check_hex_value<hexadecimal<std::uint64_t, hex::prefix::none, hex::letter_case::mixed, 16>>(std::numeric_limits<std::uint64_t>::max(), "ffffffffffffffff");
  check_hex_value<hexadecimal<std::int8_t, hex::prefix::lower, hex::letter_case::upper, 4>>(std::numeric_limits<std::int8_t>::min(), "-0x80");
  check_hex_value<hexadecimal<std::int16_t, hex::prefix::upper, hex::letter_case::upper, 6>>(std::numeric_limits<std::int16_t>::min(), "-0X8000");
  check_hex_value<hexadecimal<std::int32_t, hex::prefix::none, hex::letter_case::upper, 8>>(std::numeric_limits<std::int32_t>::min(), "-80000000");
  check_hex_value<hexadecimal<std::int64_t, hex::prefix::lower, hex::letter_case::upper, 18>>(std::numeric_limits<std::int64_t>::min(), "-0x8000000000000000");

  using padded_type = hexadecimal<std::uint16_t, hex::prefix::lower, hex::letter_case::upper, 6>;
  check_hex_value<padded_type>(std::uint16_t{0}, "0x0000");
  check_hex_value<padded_type>(std::uint16_t{0x0FFF}, "0x0FFF");
  check_hex_value<padded_type>(std::uint16_t{0x1000}, "0x1000");
}

TEST_CASE("ASCII hexadecimal states its largest value for every width")
{
  STATIC_REQUIRE(hexadecimal<std::uint16_t>::max_value(0) == 0);
  STATIC_REQUIRE(hexadecimal<std::uint16_t>::max_value(2) == 0xFF);
  STATIC_REQUIRE(hexadecimal<std::uint16_t>::max_value(4) == 0xFFFF);
  STATIC_REQUIRE(hexadecimal<std::uint16_t>::max_value(9) == 0xFFFF);
  // The prefix takes two of the bytes.
  STATIC_REQUIRE(hexadecimal<std::uint16_t, hex::prefix::lower>::max_value(2) == 0);
  STATIC_REQUIRE(hexadecimal<std::uint16_t, hex::prefix::lower>::max_value(4) == 0xFF);
}
