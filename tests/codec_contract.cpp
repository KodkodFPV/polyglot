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
#include <array>
#include <string>
#include <string_view>
#include <span>
#include <expected>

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
  CHECK(codec.encode(value, std::span{bytes}.first(expected.size() - 1)) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(codec.encode(value, {}) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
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

TEST_CASE("binary codecs declare the size of their values")
{
  STATIC_REQUIRE(bin::integer_le<std::uint32_t>::encoded_size == 4);
  STATIC_REQUIRE(bin::integer_be<std::int16_t>::encoded_size == 2);
  STATIC_REQUIRE(bin::float_le<float>::encoded_size == 4);
  STATIC_REQUIRE(bin::float_be<double>::encoded_size == 8);
}
