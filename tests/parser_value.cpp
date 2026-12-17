#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_binary.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <array>
#include <string_view>
#include <span>
#include <expected>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

enum class FieldId
{
  First,
  Second,
  Third,
  Fourth,
};

struct RejectFF
{
  using ValueT = std::uint8_t;

  static constexpr bool accepts_size(std::size_t size) noexcept { return size == 1; }

  std::expected<std::uint8_t, polyglot::err::ID> decode(std::span<const std::uint8_t> bytes) const noexcept
  {
    if (bytes.size() != 1 || bytes[0] == 0xFF)
      return std::unexpected(polyglot::err::ID::CodecInvalidCharacter);
    return bytes[0];
  }
};

struct EmptyValue
{
  using ValueT = int;

  static constexpr bool accepts_size(std::size_t width) noexcept { return width == 0; }

  std::expected<int, polyglot::err::ID> decode(std::span<const std::uint8_t> bytes) const noexcept
  {
    if (!bytes.empty())
      return std::unexpected(polyglot::err::ID::CodecInvalidSize);
    return 42;
  }
};

TEST_CASE("parser accepts empty Value representations with all four size policies")
{
  using Frame = polyglot::schema::Frame<field::Value<int, 1, size::Fixed<0>, EmptyValue>, field::Value<int, 2, size::Dynamic<1, U8>, EmptyValue>, field::Value<int, 3, size::Terminated<';'>, EmptyValue>, field::Value<int, 4, size::Remaining, EmptyValue>, field::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}}, [&](const polyglot::schema::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get_value<1>() == 42);
    CHECK(data.get_value<2>() == 42);
    CHECK(data.get_value<3>() == 42);
    CHECK(data.get_value<4>() == 42);
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 3> input{0, ';', '!'};
  CHECK(parser.process(std::span{input}.first(2)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  CHECK(calls == 0);
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser decodes only value bytes and recovers after codec errors")
{
  using Frame = polyglot::schema::Frame<field::Value<std::uint8_t, FieldId::First, size::Fixed<1>, RejectFF>, field::Bytes<FieldId::First, size::Fixed<1>>, field::Value<std::uint8_t, FieldId::Second, size::Dynamic<1, U8>, RejectFF>, field::Value<std::uint8_t, FieldId::Third, size::Terminated<','>, RejectFF>>;
  const std::array<std::uint8_t, 6> valid{0x10, 0x41, 1, 0x20, 0x30, ','};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}}, [&](const polyglot::schema::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get_value<FieldId::First>() == 0x10);
    CHECK(data.get_bytes<FieldId::First>().data() == valid.data() + 1);
    CHECK(data.get_bytes<FieldId::First>().size() == 1);
    CHECK(data.get_value<FieldId::Second>() == 0x20);
    CHECK(data.get_value<FieldId::Third>() == 0x30);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 1);
  const std::array<std::uint8_t, 6> invalid_first{0xFF, 0x41, 1, 0x20, 0x30, ','};
  {
    auto result = parser.process(invalid_first);
    CHECK(result == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  }
  const std::array<std::uint8_t, 6> invalid_second{0x10, 0x41, 1, 0xFF, 0x30, ','};
  {
    auto result = parser.process(invalid_second);
    CHECK(result == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  }
  const std::array<std::uint8_t, 6> invalid_third{0x10, 0x41, 1, 0x20, 0xFF, ','};
  {
    auto result = parser.process(invalid_third);
    CHECK(result == std::unexpected(polyglot::err::ID::CodecInvalidCharacter));
  }
  CHECK(parser.process(std::span{valid}.first(5)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  CHECK(calls == 1);
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 2);
}

TEST_CASE("parser resolves a Remaining value from a stop marker")
{
  using RemainingValue = polyglot::schema::Frame<field::Value<std::uint8_t, FieldId::Fourth, size::Remaining, RejectFF>, field::Stop<'!'>>;
  polyglot::Parser remaining{RemainingValue{{}, {}}, [](const polyglot::schema::FrameData<RemainingValue>& data)
  {
    CHECK(data.get_value<FieldId::Fourth>() == 0x40);
  }};
  REQUIRE(remaining.ok());
  const std::array<std::uint8_t, 2> remaining_valid{0x40, '!'};
  CHECK(remaining.process(remaining_valid) == remaining_valid.size());
}

TEST_CASE("parser resolves a Remaining value from Length and excludes its fixed suffix")
{
  using Decimal = polyglot::codec::ascii::Decimal<std::int16_t>;
  using Frame = polyglot::schema::Frame<field::Length<1, 2, 1, U8>, field::Value<std::int16_t, 1, size::Remaining, Decimal>, field::Stop<'!'>>;
  std::int16_t value = 0;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const polyglot::schema::FrameData<Frame>& data)
  {
    ++calls;
    value = data.get_value<1>();
  }};
  REQUIRE(parser.ok());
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
    using Frame = polyglot::schema::Frame<field::Value<std::uint8_t, 1, size::Dynamic<1, U8>, U8>>;
    polyglot::Parser parser{Frame{{}}, [&](const auto&) { ++calls; }};
    REQUIRE(parser.ok());
    const std::array<std::uint8_t, 1> input{0};
    CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::CodecInvalidSize));
  }
  SECTION("terminated value exceeds codec width")
  {
    using Frame = polyglot::schema::Frame<field::Value<std::uint8_t, 1, size::Terminated<','>, U8>>;
    polyglot::Parser parser{Frame{{}}, [&](const auto&) { ++calls; }};
    REQUIRE(parser.ok());
    const std::array<std::uint8_t, 3> input{1, 2, ','};
    CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::CodecInvalidSize));
  }
  SECTION("Remaining value exceeds codec width")
  {
    using Frame = polyglot::schema::Frame<field::Value<std::uint8_t, 1, size::Remaining, U8>, field::Stop<'!'>>;
    polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};
    REQUIRE(parser.ok());
    const std::array<std::uint8_t, 3> input{1, 2, '!'};
    CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::CodecInvalidSize));
  }
  CHECK(calls == 0);
}

TEST_CASE("parser reads ASCII decimal value field")
{
  using Decimal = polyglot::codec::ascii::Decimal<std::uint16_t>;
  using Frame = polyglot::schema::Frame<field::Value<std::uint16_t, 7, size::Fixed<4>, Decimal>>;
  const std::array<std::uint8_t, 4> bytes{'4', '2', 0, 0};

  polyglot::Parser parser{Frame{{}}, [](const polyglot::schema::FrameData<Frame>& data)
  {
    CHECK(data.get_value<7>() == 42);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(bytes) == bytes.size());
}

TEST_CASE("parser reads fixed-width ASCII binary value field")
{
  using Binary = polyglot::codec::ascii::Binary<std::uint8_t>;
  using Frame = polyglot::schema::Frame<field::Value<std::uint8_t, 8, size::Fixed<8>, Binary>>;
  const std::array<std::uint8_t, 8> bytes{'0', '1', '0', '1', '0', '0', '1', '0'};

  polyglot::Parser parser{Frame{{}}, [](const polyglot::schema::FrameData<Frame>& data)
  {
    CHECK(data.get_value<8>() == 82);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(bytes) == bytes.size());
}

TEST_CASE("parser exposes ASCII text values without copying")
{
  using Text = polyglot::codec::ascii::Text;
  static_assert(std::is_same_v<Text::ValueT, std::string_view>);

  using Frame = polyglot::schema::Frame<field::Value<std::string_view, 9, size::Fixed<4>, Text>>;
  const std::array<std::uint8_t, 4> valid{'O', 'K', 0, 0};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::schema::FrameData<Frame>& data)
  {
    ++calls;
    static_assert(std::is_same_v<decltype(data.get_value<9>()), const std::string_view&>);
    CHECK(data.get_value<9>().compare("OK") == 0);
    CHECK(data.get_value<9>().data() == reinterpret_cast<const char*>(valid.data()));
    const auto value = data.get_value<std::string_view>(0);
    REQUIRE(value.has_value());
    CHECK(&value->get() == &data.get_value<9>());
  }};

  REQUIRE(parser.ok());
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 1);

  const std::array<std::uint8_t, 4> invalid{'O', 0, 'K', 0};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::CodecInvalidFormat));
  CHECK(calls == 1);
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 2);
}
