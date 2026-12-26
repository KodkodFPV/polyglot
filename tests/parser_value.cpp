#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <array>
#include <string_view>
#include <span>
#include <expected>

namespace size = polyglot::size;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

enum class field_id
{
  first,
  second,
  third,
  fourth,
};

struct reject_ff
{
  using value_type = std::uint8_t;

  static constexpr bool accepts_size(std::size_t size) noexcept { return size == 1; }

  std::expected<std::uint8_t, polyglot::err::id> decode(std::span<const std::uint8_t> bytes) const noexcept
  {
    if (bytes.size() != 1 || bytes[0] == 0xFF)
      return std::unexpected(polyglot::err::id::codec_invalid_character);
    return bytes[0];
  }

  std::expected<std::size_t, polyglot::err::id> encode(std::uint8_t value, std::span<std::uint8_t> bytes) const noexcept
  {
    if (bytes.size() != 1 || value == 0xFF)
      return std::unexpected(polyglot::err::id::codec_invalid_size);
    bytes[0] = value;
    return 1;
  }
};

struct empty_value
{
  using value_type = int;

  static constexpr bool accepts_size(std::size_t width) noexcept { return width == 0; }

  std::expected<int, polyglot::err::id> decode(std::span<const std::uint8_t> bytes) const noexcept
  {
    if (!bytes.empty())
      return std::unexpected(polyglot::err::id::codec_invalid_size);
    return 42;
  }

  std::expected<std::size_t, polyglot::err::id> encode(int value, std::span<std::uint8_t> bytes) const noexcept
  {
    if (value != 42 || !bytes.empty())
      return std::unexpected(polyglot::err::id::codec_invalid_size);
    return 0;
  }
};

TEST_CASE("parser accepts empty value representations with variable size policies")
{
  using frame = polyglot::frame<polyglot::field<2, polyglot::value<int, size::dynamic<1, u8>, empty_value>>, polyglot::field<3, polyglot::value<int, size::terminated<';'>, empty_value>>, polyglot::field<4, polyglot::value<int, size::to_region_end, empty_value>>, polyglot::stop<'!'>>;
  std::size_t calls = 0;
  polyglot::parser parser{frame{{}, {}, {}, {}}, [&](const polyglot::frame_data<frame>& data) {
    ++calls;
    CHECK(data.get<2>().value() == 42);
    CHECK(data.get<3>().value() == 42);
    CHECK(data.get<4>().value() == 42);
  }};
  const std::array<std::uint8_t, 3> input{0, ';', '!'};
  CHECK(parser.process(std::span{input}.first(2)) == std::unexpected(polyglot::err::id::frame_not_ready));
  CHECK(calls == 0);
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser decodes only value bytes and recovers after codec errors")
{
  using frame = polyglot::frame<polyglot::field<field_id::first, polyglot::value<std::uint8_t, size::fixed<1>, reject_ff>>, polyglot::field<field_id::fourth, polyglot::bytes<size::fixed<1>>>, polyglot::field<field_id::second, polyglot::value<std::uint8_t, size::dynamic<1, u8>, reject_ff>>, polyglot::field<field_id::third, polyglot::value<std::uint8_t, size::terminated<','>, reject_ff>>>;
  const std::array<std::uint8_t, 6> valid{0x10, 0x41, 1, 0x20, 0x30, ','};
  std::size_t calls = 0;
  polyglot::parser parser{frame{{}, {}, {}, {}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(data.get<field_id::first>().value() == 0x10);
    CHECK(data.get<field_id::fourth>()->data() == valid.data() + 1);
    CHECK(data.get<field_id::fourth>()->size() == 1);
    CHECK(data.get<field_id::second>().value() == 0x20);
    CHECK(data.get<field_id::third>().value() == 0x30);
  }};
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 1);
  const std::array<std::uint8_t, 6> invalid_first{0xFF, 0x41, 1, 0x20, 0x30, ','};
  {
    auto result = parser.process(invalid_first);
    CHECK(result == std::unexpected(polyglot::err::id::codec_invalid_character));
  }
  const std::array<std::uint8_t, 6> invalid_second{0x10, 0x41, 1, 0xFF, 0x30, ','};
  {
    auto result = parser.process(invalid_second);
    CHECK(result == std::unexpected(polyglot::err::id::codec_invalid_character));
  }
  const std::array<std::uint8_t, 6> invalid_third{0x10, 0x41, 1, 0x20, 0xFF, ','};
  {
    auto result = parser.process(invalid_third);
    CHECK(result == std::unexpected(polyglot::err::id::codec_invalid_character));
  }
  CHECK(parser.process(std::span{valid}.first(5)) == std::unexpected(polyglot::err::id::frame_not_ready));
  CHECK(calls == 1);
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 2);
}

TEST_CASE("parser resolves a to_region_end value from length and excludes its fixed suffix")
{
  using decimal = polyglot::codec::ascii::decimal<std::int16_t>;
  using frame = polyglot::frame<polyglot::length<1, 2, 1, u8>, polyglot::field<1, polyglot::value<std::int16_t, size::to_region_end, decimal>>, polyglot::stop<'!'>>;
  std::int16_t value = 0;
  std::size_t calls = 0;
  polyglot::parser parser{frame{{}, {}, {}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    value = data.get<1>().value();
  }};
  const std::array<std::uint8_t, 5> first{4, '-', '4', '2', '!'};
  CHECK(parser.process(first) == first.size());
  CHECK(value == -42);
  const std::array<std::uint8_t, 3> second{2, '7', '!'};
  CHECK(parser.process(second) == second.size());
  CHECK(value == 7);
  CHECK(calls == 2);
}

TEST_CASE("parser propagates value codec errors for locally bounded fields")
{
  std::size_t calls = 0;
  SECTION("dynamic size is zero")
  {
    using frame = polyglot::frame<polyglot::field<1, polyglot::value<std::uint8_t, size::dynamic<1, u8>, u8>>>;
    polyglot::parser parser{frame{{}}, [&](const auto&) { ++calls; }};
    const std::array<std::uint8_t, 1> input{0};
    CHECK(parser.process(input) == std::unexpected(polyglot::err::id::codec_invalid_size));
  }
  SECTION("terminated value exceeds codec width")
  {
    using frame = polyglot::frame<polyglot::field<1, polyglot::value<std::uint8_t, size::terminated<','>, u8>>>;
    polyglot::parser parser{frame{{}}, [&](const auto&) { ++calls; }};
    const std::array<std::uint8_t, 3> input{1, 2, ','};
    CHECK(parser.process(input) == std::unexpected(polyglot::err::id::codec_invalid_size));
  }
  SECTION("to_region_end value exceeds codec width")
  {
    using frame = polyglot::frame<polyglot::field<1, polyglot::value<std::uint8_t, size::to_region_end, u8>>, polyglot::stop<'!'>>;
    polyglot::parser parser{frame{{}, {}}, [&](const auto&) { ++calls; }};
    const std::array<std::uint8_t, 3> input{1, 2, '!'};
    CHECK(parser.process(input) == std::unexpected(polyglot::err::id::codec_invalid_size));
  }
  CHECK(calls == 0);
}

TEST_CASE("parser copies an ASCII text to the buffer of the application")
{
  using text = polyglot::codec::ascii::text;
  static_assert(std::is_same_v<text::value_type, std::string_view>);

  using frame = polyglot::frame<polyglot::field<9, polyglot::value<std::string_view, size::fixed<4>, text>>>;
  const std::array<std::uint8_t, 4> valid{'O', 'K', 0, 0};
  std::size_t calls = 0;
  polyglot::parser parser{frame{{}}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    // The padding takes no room.
    std::array<char, 2> buffer{};
    const auto value = data.get<9>(buffer);
    REQUIRE(value.has_value());
    CHECK(value->compare("OK") == 0);
    CHECK(value->data() == buffer.data());
    CHECK(data.get<9>(std::span{buffer}.first(1)) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  }};

  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 1);

  const std::array<std::uint8_t, 4> invalid{'O', 0, 'K', 0};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::id::codec_invalid_format));
  CHECK(calls == 1);
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 2);
}
