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

using polyglot::codec::ascii::Binary;
namespace bin = polyglot::codec::ascii::bin;

template<typename Codec, typename T>
void check_binary_value(T value, std::string_view expected)
{
  Codec codec;
  std::array<std::uint8_t, 68> bytes{};
  bytes.fill('?');
  auto output = std::span{bytes}.subspan(1, expected.size());

  REQUIRE_FALSE(codec.encode(value, output).has_value());
  CHECK(std::string_view(reinterpret_cast<const char*>(output.data()), output.size()).compare(expected) == 0);
  CHECK(codec.decode(output) == value);
  CHECK(bytes.front() == '?');
  CHECK(std::all_of(bytes.begin() + 1 + expected.size(), bytes.end(), [](std::uint8_t byte) { return byte == '?'; }));

  bytes.fill('?');
  CHECK(codec.encode(value, output.first(output.size() - 1)) == polyglot::err::ID::CodecInvalidSize);
  CHECK(std::all_of(bytes.begin(), bytes.end(), [](std::uint8_t byte) { return byte == '?'; }));
  CHECK(codec.encode(value, std::span{bytes}.subspan(1, expected.size() + 1)) == polyglot::err::ID::CodecInvalidSize);
  CHECK(std::all_of(bytes.begin(), bytes.end(), [](std::uint8_t byte) { return byte == '?'; }));
}

TEST_CASE("ASCII binary padding handles full-width digits and the padding boundary")
{
  check_binary_value<Binary<std::int8_t>>(std::int8_t{-1}, "11111111");
  check_binary_value<Binary<std::int8_t, bin::Prefix::Lower>>(std::numeric_limits<std::int8_t>::min(), "0b10000000");
  check_binary_value<Binary<std::int16_t, bin::Prefix::Upper>>(std::numeric_limits<std::int16_t>::min(), "0B1000000000000000");
  check_binary_value<Binary<std::int32_t>>(std::numeric_limits<std::int32_t>::min(), "10000000000000000000000000000000");
  check_binary_value<Binary<std::int64_t, bin::Prefix::Lower>>(std::numeric_limits<std::int64_t>::min(), "0b1000000000000000000000000000000000000000000000000000000000000000");
  check_binary_value<Binary<std::uint8_t, bin::Prefix::Upper>>(std::uint8_t{255}, "0B11111111");
  check_binary_value<Binary<std::uint64_t>>(std::numeric_limits<std::uint64_t>::max(), "1111111111111111111111111111111111111111111111111111111111111111");

  using Padded = Binary<std::uint8_t, bin::Prefix::Lower>;
  check_binary_value<Padded>(std::uint8_t{0}, "0b00000000");
  check_binary_value<Padded>(std::uint8_t{1}, "0b00000001");
  check_binary_value<Padded>(std::uint8_t{127}, "0b01111111");
  check_binary_value<Padded>(std::uint8_t{128}, "0b10000000");
}

TEST_CASE("ASCII binary integer codec and prefix policies")
{
  static_assert(Binary<std::uint8_t>::accepts_size(8));
  static_assert(!Binary<std::uint8_t>::accepts_size(7));
  Binary<std::int16_t, bin::Prefix::Lower> lower;
  std::array<std::uint8_t, 18> bytes{};
  REQUIRE_FALSE(lower.encode(-1, bytes));
  CHECK(ascii_text(bytes).compare("0b1111111111111111") == 0);
  REQUIRE_FALSE(lower.encode(1, bytes));
  CHECK(ascii_text(bytes).compare("0b0000000000000001") == 0);
  REQUIRE_FALSE(lower.encode(-42, bytes).has_value());
  CHECK(ascii_text(bytes).compare("0b1111111111010110") == 0);
  CHECK(lower.decode(bytes) == -42);
  CHECK(lower.decode(ascii_bytes("0B1111111111010110")) == std::unexpected(polyglot::err::ID::CodecInvalidFormat));
  CHECK(lower.decode(ascii_bytes("001111111111010110")) == std::unexpected(polyglot::err::ID::CodecInvalidFormat));
  CHECK(lower.decode(ascii_bytes("-0b111111111101011")) == std::unexpected(polyglot::err::ID::CodecInvalidFormat));

  Binary<std::int16_t, bin::Prefix::Upper> upper;
  REQUIRE_FALSE(upper.encode(-42, bytes).has_value());
  CHECK(ascii_text(bytes).compare("0B1111111111010110") == 0);
  CHECK(upper.decode(bytes) == -42);
  CHECK(upper.decode(ascii_bytes("0b1111111111010110")) == std::unexpected(polyglot::err::ID::CodecInvalidFormat));

  Binary<std::int8_t> plain;
  CHECK(plain.decode(ascii_bytes("01010010")) == 82);
  CHECK(plain.decode(ascii_bytes("10101101")) == -83);
  CHECK(plain.decode(ascii_bytes("10000000")) == std::numeric_limits<std::int8_t>::min());
  CHECK(plain.decode(ascii_bytes("11111111")) == -1);
  CHECK(plain.decode(ascii_bytes("-0000001")) == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  CHECK(plain.decode(ascii_bytes("0b101010")) == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  CHECK(plain.decode(ascii_bytes("00000012")) == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  CHECK(plain.decode(ascii_bytes("0000001x")) == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  std::array<std::uint8_t, 8> plain_bytes{};
  REQUIRE_FALSE(plain.encode(-1, plain_bytes).has_value());
  CHECK(ascii_text(plain_bytes).compare("11111111") == 0);
  plain_bytes.fill('X');
  REQUIRE_FALSE(plain.encode(1, plain_bytes).has_value());
  CHECK(ascii_text(plain_bytes).compare("00000001") == 0);
  std::array<std::uint8_t, 7> narrow{};
  CHECK(plain.encode(2, narrow) == polyglot::err::ID::CodecInvalidSize);

  Binary<std::uint8_t> unsigned8;
  CHECK(unsigned8.decode(ascii_bytes("00001010")) == 10);
  CHECK(unsigned8.decode(ascii_bytes("10101101")) == 173);

  Binary<std::int64_t> signed64;
  std::array<std::uint8_t, 64> minimum{};
  REQUIRE_FALSE(signed64.encode(std::numeric_limits<std::int64_t>::min(), minimum).has_value());
  CHECK(signed64.decode(minimum) == std::numeric_limits<std::int64_t>::min());

  Binary<std::uint64_t> unsigned64;
  std::array<std::uint8_t, 64> maximum{};
  REQUIRE_FALSE(unsigned64.encode(std::numeric_limits<std::uint64_t>::max(), maximum).has_value());
  CHECK(unsigned64.decode(maximum) == std::numeric_limits<std::uint64_t>::max());
}

TEST_CASE("ASCII binary encoder failure stays within the caller span")
{
  std::array<std::uint8_t, 5> guarded{'L', 'Z', 'Z', 'Z', 'R'};
  auto output = std::span{guarded}.subspan(1, 3);
  CHECK((Binary<std::int16_t, bin::Prefix::Upper>{}.encode(-1, output) == polyglot::err::ID::CodecInvalidSize));
  CHECK(guarded.front() == 'L');
  CHECK(guarded.back() == 'R');
}
