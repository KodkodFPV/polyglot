#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/ascii_text.hpp>

#include <cstdint>
#include <array>
#include <string_view>
#include <span>
#include <expected>

using polyglot::codec::ascii::text;

TEST_CASE("ASCII text encodes only its characters and decodes padded fields")
{
  text codec;
  static_assert(text::accepts_size(0));
  static_assert(text::accepts_size(1));

  std::array<std::uint8_t, 2> exact{'?', '?'};
  REQUIRE(codec.encode("OK", exact) == exact.size());
  CHECK((exact == std::array<std::uint8_t, 2>{'O', 'K'}));
  auto exact_text = codec.decode(exact);
  REQUIRE(exact_text.has_value());
  CHECK(exact_text->compare("OK") == 0);

  std::array<std::uint8_t, 4> padded{'?', '?', '?', '?'};
  REQUIRE(codec.encode("OK", padded) == 2);
  CHECK((padded == std::array<std::uint8_t, 4>{'O', 'K', '?', '?'}));

  padded = {'O', 'K', 0, 0};
  auto decoded = codec.decode(padded);
  REQUIRE(decoded.has_value());
  CHECK(decoded->compare("OK") == 0);
  CHECK(decoded->data() == reinterpret_cast<const char*>(padded.data()));

  REQUIRE(codec.encode("", padded) == 0);
  CHECK((padded == std::array<std::uint8_t, 4>{'O', 'K', 0, 0}));

  padded = {};
  auto empty = codec.decode(padded);
  REQUIRE(empty.has_value());
  CHECK(empty->empty());
}

TEST_CASE("ASCII text may be empty")
{
  text codec;
  CHECK(codec.encode("", {}) == 0);
  const auto decoded = codec.decode({});
  REQUIRE(decoded.has_value());
  CHECK(decoded->empty());
}

TEST_CASE("ASCII text accepts the full seven-bit character set except embedded zero")
{
  text codec;
  const std::array<char, 4> characters{1, '\t', '\n', static_cast<char>(0x7F)};
  const std::string_view text{characters.data(), characters.size()};
  std::array<std::uint8_t, 4> bytes{};

  REQUIRE(codec.encode(text, bytes) == bytes.size());
  CHECK((bytes == std::array<std::uint8_t, 4>{1, '\t', '\n', 0x7F}));
  auto decoded = codec.decode(bytes);
  REQUIRE(decoded.has_value());
  CHECK(decoded->compare(text) == 0);
}

TEST_CASE("ASCII text rejects malformed padding and non-ASCII bytes")
{
  text codec;
  CHECK(codec.decode(std::array<std::uint8_t, 4>{'A', 0, 'B', 0}) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(codec.decode(std::array<std::uint8_t, 4>{'A', 0, 0, 'B'}) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(codec.decode(std::array<std::uint8_t, 2>{0x80, 0}) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.decode(std::array<std::uint8_t, 2>{'A', 0xFF}) == std::unexpected(polyglot::err::id::codec_invalid_character));

  std::array<std::uint8_t, 3> output{'?', '?', '?'};
  const std::array<char, 1> non_ascii{static_cast<char>(0x80)};
  CHECK(codec.encode(std::string_view{non_ascii.data(), non_ascii.size()}, output) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.encode(std::string_view{"A\0B", 3}, output) == std::unexpected(polyglot::err::id::codec_invalid_character));
  CHECK(codec.encode("ABCD", output) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK((output == std::array<std::uint8_t, 3>{'?', '?', '?'}));
  CHECK(codec.encode("A", {}) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("ASCII text writes only within the supplied span")
{
  text codec;
  std::array<std::uint8_t, 5> guarded{'L', '?', '?', '?', 'R'};
  REQUIRE(codec.encode("A", std::span{guarded}.subspan(1, 3)) == 1);
  CHECK((guarded == std::array<std::uint8_t, 5>{'L', 'A', '?', '?', 'R'}));
}
