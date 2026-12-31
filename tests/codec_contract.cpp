#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/binary_integer_be.hpp>
#include <polyglot/codec/binary_float_le.hpp>
#include <polyglot/codec/binary_float_be.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_hexadecimal.hpp>
#include <polyglot/codec/ascii_binary.hpp>
#include <polyglot/codec/ascii_float.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <limits>
#include <charconv>
#include <array>
#include <string_view>
#include <span>
#include <expected>
#include <string>

namespace ascii = polyglot::codec::ascii;
namespace bin = polyglot::codec::bin;

template<typename Codec>
void check_ascii_output(typename Codec::value_type value, std::string_view expected)
{
  Codec codec;
  std::array<std::uint8_t, 32> bytes{};
  bytes.fill('?');

  CHECK(codec.encode(value, std::span{bytes}.first(expected.size() + 2)) == expected.size());
  CHECK(ascii_text(std::span{bytes}.first(expected.size() + 2)).compare(std::string{expected} + "??") == 0);

  CHECK(codec.encode(value, std::span{bytes}.first(expected.size())) == expected.size());
  CHECK(codec.encode(value, std::span{bytes}.first(expected.size() - 1)) == std::unexpected(polyglot::err::codec::output_buffer_too_small));
  CHECK(codec.encode(value, {}) == std::unexpected(polyglot::err::codec::output_buffer_too_small));
}

TEST_CASE("ASCII codecs return the size of the text and leave the spare output bytes")
{
  check_ascii_output<ascii::decimal<std::int16_t>>(-42, "-42");
  check_ascii_output<ascii::decimal<std::uint8_t>>(7, "7");
  check_ascii_output<ascii::hexadecimal<std::int16_t, ascii::hex::prefix::lower>>(-42, "-0x2A");
  check_ascii_output<ascii::binary<std::uint8_t, ascii::bin::prefix::lower>>(5, "0b00000101");
  check_ascii_output<ascii::floating_point<double>>(-12.5, "-12.5");
  check_ascii_output<ascii::text>("OK", "OK");
  check_ascii_output<ascii::text>("A", "A");
}

TEST_CASE("ASCII numbers get zeros after the sign and prefix up to their width")
{
  using ascii::bin::prefix::none;
  namespace hex = ascii::hex;

  check_ascii_output<ascii::decimal<std::int16_t, 5>>(5, "00005");
  check_ascii_output<ascii::decimal<std::int16_t, 5>>(-5, "-0005");
  check_ascii_output<ascii::decimal<std::int16_t, 5>>(0, "00000");
  check_ascii_output<ascii::decimal<std::uint16_t, 2>>(12345, "12345");

  check_ascii_output<ascii::hexadecimal<std::uint8_t, hex::prefix::lower, hex::letter_case::upper, 6>>(0x2A, "0x002A");
  check_ascii_output<ascii::hexadecimal<std::int8_t, hex::prefix::lower, hex::letter_case::upper, 6>>(-1, "-0x001");
  check_ascii_output<ascii::hexadecimal<std::uint16_t, hex::prefix::lower, hex::letter_case::upper, 6>>(0x0FFF, "0x0FFF");
  check_ascii_output<ascii::hexadecimal<std::uint16_t, hex::prefix::lower, hex::letter_case::upper, 4>>(0x0FFF, "0xFFF");

  check_ascii_output<ascii::binary<std::uint8_t>>(5, "00000101");
  check_ascii_output<ascii::binary<std::uint8_t, none, 4>>(5, "0101");
  check_ascii_output<ascii::binary<std::uint8_t, none, 4>>(200, "11001000");
  check_ascii_output<ascii::binary<std::uint8_t, none, 1>>(0, "0");
  check_ascii_output<ascii::binary<std::uint8_t, ascii::bin::prefix::lower, 6>>(5, "0b0101");
  check_ascii_output<ascii::binary<std::int8_t, none, 10>>(-1, "0011111111");

  check_ascii_output<ascii::floating_point<double, std::chars_format::fixed, 3, 9>>(807.038, "00807.038");
  check_ascii_output<ascii::floating_point<double, std::chars_format::fixed, 1, 6>>(-1.5, "-001.5");
  check_ascii_output<ascii::floating_point<double, std::chars_format::fixed, 2, 8>>(12.3456, "00012.35");
  check_ascii_output<ascii::floating_point<float, std::chars_format::general, 6, 5>>(2.5f, "002.5");
}

TEST_CASE("infinity and NaN get no zeros")
{
  using number = ascii::floating_point<double, std::chars_format::general, 6, 6>;
  check_ascii_output<number>(std::numeric_limits<double>::infinity(), "inf");
  check_ascii_output<number>(-std::numeric_limits<double>::infinity(), "-inf");
  check_ascii_output<number>(std::numeric_limits<double>::quiet_NaN(), "nan");
}

TEST_CASE("decoding a number does not depend on its width")
{
  CHECK(ascii::decimal<std::uint16_t, 5>{}.decode(ascii_bytes("42")) == 42);
  CHECK(ascii::decimal<std::int16_t, 5>{}.decode(ascii_bytes("-0005")) == -5);
  CHECK(ascii::hexadecimal<std::int8_t, ascii::hex::prefix::lower, ascii::hex::letter_case::upper, 6>{}.decode(ascii_bytes("-0x001")) == -1);
  CHECK(ascii::hexadecimal<std::int8_t, ascii::hex::prefix::lower, ascii::hex::letter_case::upper, 6>{}.decode(ascii_bytes("0x1")) == 1);
  CHECK(ascii::floating_point<double, std::chars_format::fixed, 1, 6>{}.decode(ascii_bytes("-001.5")) == -1.5);
  CHECK(ascii::floating_point<double, std::chars_format::fixed, 1, 6>{}.decode(ascii_bytes("1.5")) == 1.5);
}

TEST_CASE("binary codecs declare the size of their values")
{
  STATIC_REQUIRE(bin::integer_le<std::uint32_t>::encoded_size == 4);
  STATIC_REQUIRE(bin::integer_be<std::int16_t>::encoded_size == 2);
  STATIC_REQUIRE(bin::float_le<float>::encoded_size == 4);
  STATIC_REQUIRE(bin::float_be<double>::encoded_size == 8);
}
