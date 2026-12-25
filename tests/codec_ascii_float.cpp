#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/ascii_float.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <bit>
#include <limits>
#include <initializer_list>
#include <cmath>
#include <charconv>
#include <array>
#include <span>
#include <expected>

using polyglot::codec::ascii::floating_point;

TEST_CASE("ASCII float places text first and leaves the other bytes")
{
  floating_point<float, std::chars_format::fixed, 1> codec;
  std::array<std::uint8_t, 8> bytes{'?', '?', '?', '?', '?', '?', '?', '?'};
  REQUIRE(codec.encode(-12.5f, bytes) == 5);
  CHECK(ascii_text(bytes).compare("-12.5???") == 0);
  CHECK(codec.decode(std::array<std::uint8_t, 8>{'-', '1', '2', '.', '5', 0, 0, 0}) == -12.5f);

  std::array<std::uint8_t, 5> exact{};
  REQUIRE(codec.encode(-12.5f, exact) == exact.size());
  CHECK(ascii_text(exact).compare("-12.5") == 0);
  CHECK(codec.decode(exact) == -12.5f);

  std::array<std::uint8_t, 4> narrow{};
  CHECK(codec.encode(-12.5f, narrow) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(codec.encode(1.0f, {}) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(codec.decode({}) == std::unexpected(polyglot::err::id::codec_invalid_format));

  std::array<std::uint8_t, 7> guarded{'L', '?', '?', '?', '?', '?', 'R'};
  REQUIRE(codec.encode(-12.5f, std::span{guarded}.subspan(1, 5)) == 5);
  CHECK(guarded.front() == 'L');
  CHECK(guarded.back() == 'R');
}

TEST_CASE("ASCII float writing format and precision are compile-time parameters")
{
  floating_point<float, std::chars_format::fixed, 2> fixed;
  std::array<std::uint8_t, 8> bytes{'?', '?', '?', '?', '?', '?', '?', '?'};
  REQUIRE(fixed.encode(12.3456f, bytes) == 5);
  CHECK(ascii_text(bytes).compare("12.35???") == 0);
  CHECK(fixed.decode(std::span{bytes}.first(5)) == 12.35f);

  std::array<std::uint8_t, 5> exact{};
  REQUIRE(fixed.encode(12.0f, exact) == exact.size());
  CHECK(ascii_text(exact).compare("12.00") == 0);
  CHECK(fixed.encode(12.0f, std::span{exact}.first(4)) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  floating_point<float, std::chars_format::fixed, 0> no_fraction;
  std::array<std::uint8_t, 3> integer{};
  REQUIRE(no_fraction.encode(12.0f, integer) == 2);
  CHECK((integer == std::array<std::uint8_t, 3>{'1', '2', 0}));

  floating_point<double, std::chars_format::fixed> double_codec;
  std::array<std::uint8_t, 12> double_bytes{};
  REQUIRE(double_codec.encode(-12.5, double_bytes) == 10);
  CHECK((double_bytes == std::array<std::uint8_t, 12>{'-', '1', '2', '.', '5', '0', '0', '0', '0', '0', 0, 0}));
  CHECK(double_codec.decode(double_bytes) == -12.5);

  std::array<std::uint8_t, 4> small{};
  REQUIRE((floating_point<double, std::chars_format::fixed, 2>{}.encode(0.000123, small) == small.size()));
  CHECK((small == std::array<std::uint8_t, 4>{'0', '.', '0', '0'}));

  floating_point<double, std::chars_format::fixed, 25> precise;
  std::array<std::uint8_t, 32> precise_bytes{};
  REQUIRE(precise.encode(0.1, precise_bytes) == 27);
  CHECK(precise.decode(precise_bytes) == 0.1);

  floating_point<float, std::chars_format::scientific, 2> scientific;
  REQUIRE(scientific.encode(12.3456f, bytes) == bytes.size());
  CHECK(ascii_text(bytes).compare("1.23e+01") == 0);
  CHECK(scientific.decode(bytes) == 12.3f);

  floating_point<float, std::chars_format::general, 3> general;
  bytes.fill('?');
  REQUIRE(general.encode(12.3456f, bytes) == 4);
  CHECK(ascii_text(bytes).compare("12.3????") == 0);

  floating_point<double> default_codec;
  bytes.fill('?');
  REQUIRE(default_codec.encode(12.3456789, bytes) == 7);
  CHECK(ascii_text(bytes).compare("12.3457?") == 0);
}

TEST_CASE("ASCII float reader follows the selected format and accepts special values")
{
  floating_point<double, std::chars_format::fixed, 2> fixed;
  CHECK(fixed.decode(ascii_bytes("12")) == 12.0);
  CHECK(fixed.decode(ascii_bytes("12.")) == 12.0);
  CHECK(fixed.decode(ascii_bytes(".5")) == 0.5);
  CHECK(fixed.decode(ascii_bytes("-0.25")) == -0.25);
  CHECK(fixed.decode(ascii_bytes("1e3")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(fixed.decode(ascii_bytes("1.8p+1")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(fixed.decode(ascii_bytes("0x1.8p+1")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  const auto negative_zero = fixed.decode(ascii_bytes("-0"));
  REQUIRE(negative_zero);
  CHECK(std::signbit(*negative_zero));

  floating_point<double, std::chars_format::scientific, 2> scientific;
  CHECK(scientific.decode(ascii_bytes("1e3")) == 1000.0);
  CHECK(scientific.decode(ascii_bytes("1E+3")) == 1000.0);
  CHECK(scientific.decode(ascii_bytes("12")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(scientific.decode(ascii_bytes("1.8p+1")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  std::array<std::uint8_t, 5> padded{'1', 'e', '3', 0, 0};
  CHECK(scientific.decode(padded) == 1000.0);

  floating_point<double, std::chars_format::general, 2> general;
  CHECK(general.decode(ascii_bytes("12")) == 12.0);
  CHECK(general.decode(ascii_bytes("1e3")) == 1000.0);
  CHECK(general.decode(ascii_bytes("1.8p+1")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(general.decode(ascii_bytes("0x10")) == std::unexpected(polyglot::err::id::codec_invalid_character));

  const auto infinity = fixed.decode(ascii_bytes("inf"));
  REQUIRE(infinity);
  CHECK(std::isinf(*infinity));
  const auto negative_infinity = scientific.decode(ascii_bytes("-INFINITY"));
  REQUIRE(negative_infinity);
  CHECK(std::isinf(*negative_infinity));
  CHECK(std::signbit(*negative_infinity));
  const auto nan = general.decode(ascii_bytes("nan"));
  REQUIRE(nan);
  CHECK(std::isnan(*nan));
  CHECK(fixed.decode(ascii_bytes("1.23456789012345678901234567890123456789")).has_value());
}

TEST_CASE("ASCII float reader rejects malformed and out-of-range input")
{
  floating_point<float> codec;
  CHECK(codec.decode(std::array<std::uint8_t, 3>{0, 0, 0}) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(codec.decode(ascii_bytes("-")) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(codec.decode(ascii_bytes("0x")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.decode(std::array<std::uint8_t, 4>{'1', 0, '2', 0}) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.decode(ascii_bytes("+1")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.decode(ascii_bytes("12,5")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.decode(ascii_bytes("1e")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.decode(ascii_bytes("1p")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.decode(ascii_bytes("0x1p")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.decode(ascii_bytes("1e3x")) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.decode(ascii_bytes("1e1000")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(codec.decode(ascii_bytes("1e-1000")) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("ASCII float writes and reads infinity and NaN")
{
  floating_point<float, std::chars_format::fixed, 2> codec;
  std::array<std::uint8_t, 8> bytes{};
  REQUIRE(codec.encode(std::numeric_limits<float>::infinity(), bytes) == 3);
  const auto infinity = codec.decode(std::span{bytes}.first(3));
  REQUIRE(infinity);
  CHECK(std::isinf(*infinity));
  REQUIRE(codec.encode(-std::numeric_limits<float>::infinity(), bytes) == 4);
  const auto negative_infinity = codec.decode(std::span{bytes}.first(4));
  REQUIRE(negative_infinity);
  CHECK(std::signbit(*negative_infinity));
  REQUIRE(codec.encode(std::numeric_limits<float>::quiet_NaN(), bytes) == 3);
  const auto nan = codec.decode(std::span{bytes}.first(3));
  REQUIRE(nan);
  CHECK(std::isnan(*nan));
}

TEST_CASE("ASCII float can round trip values when enough fractional digits are configured")
{
  floating_point<double, std::chars_format::fixed, 17> double_codec;
  for (double value : {0.1, -0.0})
  {
    std::array<std::uint8_t, 32> bytes{};
    REQUIRE(double_codec.encode(value, bytes).has_value());
    const auto decoded = double_codec.decode(bytes);
    REQUIRE(decoded);
    CHECK(std::bit_cast<std::uint64_t>(*decoded) == std::bit_cast<std::uint64_t>(value));
  }

  floating_point<double, std::chars_format::fixed, 324> subnormal;
  std::array<std::uint8_t, 400> bytes{};
  REQUIRE(subnormal.encode(std::numeric_limits<double>::denorm_min(), bytes) == 326);
  const auto decoded_subnormal = subnormal.decode(bytes);
  REQUIRE(decoded_subnormal);
  CHECK(std::bit_cast<std::uint64_t>(*decoded_subnormal) == std::bit_cast<std::uint64_t>(std::numeric_limits<double>::denorm_min()));

  floating_point<double, std::chars_format::fixed, 0> maximum;
  REQUIRE(maximum.encode(std::numeric_limits<double>::max(), bytes) == 309);
  const auto decoded_maximum = maximum.decode(std::span{bytes}.first(309));
  REQUIRE(decoded_maximum);
  CHECK(std::bit_cast<std::uint64_t>(*decoded_maximum) == std::bit_cast<std::uint64_t>(std::numeric_limits<double>::max()));

  floating_point<float, std::chars_format::fixed, 9> float_codec;
  std::array<std::uint8_t, 16> float_bytes{};
  REQUIRE(float_codec.encode(0.1f, float_bytes) == 11);
  const auto decoded_float = float_codec.decode(float_bytes);
  REQUIRE(decoded_float);
  CHECK(std::bit_cast<std::uint32_t>(*decoded_float) == std::bit_cast<std::uint32_t>(0.1f));

  floating_point<double, std::chars_format::general, 17> precise_general;
  std::array<std::uint8_t, 32> general_bytes{};
  REQUIRE(precise_general.encode(std::numeric_limits<double>::denorm_min(), general_bytes) == 23);
  const auto decoded_general = precise_general.decode(general_bytes);
  REQUIRE(decoded_general);
  CHECK(std::bit_cast<std::uint64_t>(*decoded_general) == std::bit_cast<std::uint64_t>(std::numeric_limits<double>::denorm_min()));
}
