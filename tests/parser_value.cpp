#include <polyglot/schema/fields/containers.hpp>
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
#include <optional>
#include <expected>

namespace size = polyglot::size;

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

  std::optional<polyglot::err::ID> encode(std::uint8_t value, std::span<std::uint8_t> bytes) const noexcept
  {
    if (bytes.size() != 1 || value == 0xFF)
      return polyglot::err::ID::CodecInvalidSize;
    bytes[0] = value;
    return std::nullopt;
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

  std::optional<polyglot::err::ID> encode(int value, std::span<std::uint8_t> bytes) const noexcept
  {
    if (value != 42 || !bytes.empty())
      return polyglot::err::ID::CodecInvalidSize;
    return std::nullopt;
  }
};

TEST_CASE("parser accepts empty Value representations with variable size policies")
{
  using Frame = polyglot::Frame<polyglot::Field<2, polyglot::Value<int, size::Dynamic<1, U8>, EmptyValue>>, polyglot::Field<3, polyglot::Value<int, size::Terminated<';'>, EmptyValue>>, polyglot::Field<4, polyglot::Value<int, size::ToRegionEnd, EmptyValue>>, polyglot::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<2>().value() == 42);
    CHECK(data.get<3>().value() == 42);
    CHECK(data.get<4>().value() == 42);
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
  using Frame = polyglot::Frame<polyglot::Field<FieldId::First, polyglot::Value<std::uint8_t, size::Fixed<1>, RejectFF>>, polyglot::Field<FieldId::Fourth, polyglot::Bytes<size::Fixed<1>>>, polyglot::Field<FieldId::Second, polyglot::Value<std::uint8_t, size::Dynamic<1, U8>, RejectFF>>, polyglot::Field<FieldId::Third, polyglot::Value<std::uint8_t, size::Terminated<','>, RejectFF>>>;
  const std::array<std::uint8_t, 6> valid{0x10, 0x41, 1, 0x20, 0x30, ','};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get<FieldId::First>().value() == 0x10);
    CHECK(data.get<FieldId::Fourth>()->data() == valid.data() + 1);
    CHECK(data.get<FieldId::Fourth>()->size() == 1);
    CHECK(data.get<FieldId::Second>().value() == 0x20);
    CHECK(data.get<FieldId::Third>().value() == 0x30);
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

TEST_CASE("parser resolves a ToRegionEnd value from a stop marker")
{
  using ToRegionEndValue = polyglot::Frame<polyglot::Field<FieldId::Fourth, polyglot::Value<std::uint8_t, size::ToRegionEnd, RejectFF>>, polyglot::Stop<'!'>>;
  polyglot::Parser to_region_end{ToRegionEndValue{{}, {}}, [](const polyglot::FrameData<ToRegionEndValue>& data)
  {
    CHECK(data.get<FieldId::Fourth>().value() == 0x40);
  }};
  REQUIRE(to_region_end.ok());
  const std::array<std::uint8_t, 2> to_region_end_valid{0x40, '!'};
  CHECK(to_region_end.process(to_region_end_valid) == to_region_end_valid.size());
}

TEST_CASE("parser resolves a ToRegionEnd value from Length and excludes its fixed suffix")
{
  using Decimal = polyglot::codec::ascii::Decimal<std::int16_t>;
  using Frame = polyglot::Frame<polyglot::Length<1, 2, 1, U8>, polyglot::Field<1, polyglot::Value<std::int16_t, size::ToRegionEnd, Decimal>>, polyglot::Stop<'!'>>;
  std::int16_t value = 0;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    value = data.get<1>().value();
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
    using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Value<std::uint8_t, size::Dynamic<1, U8>, U8>>>;
    polyglot::Parser parser{Frame{{}}, [&](const auto&) { ++calls; }};
    REQUIRE(parser.ok());
    const std::array<std::uint8_t, 1> input{0};
    CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::CodecInvalidSize));
  }
  SECTION("terminated value exceeds codec width")
  {
    using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Value<std::uint8_t, size::Terminated<','>, U8>>>;
    polyglot::Parser parser{Frame{{}}, [&](const auto&) { ++calls; }};
    REQUIRE(parser.ok());
    const std::array<std::uint8_t, 3> input{1, 2, ','};
    CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::CodecInvalidSize));
  }
  SECTION("ToRegionEnd value exceeds codec width")
  {
    using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Value<std::uint8_t, size::ToRegionEnd, U8>>, polyglot::Stop<'!'>>;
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
  using Frame = polyglot::Frame<polyglot::Field<7, polyglot::Value<std::uint16_t, size::Fixed<4>, Decimal>>>;
  const std::array<std::uint8_t, 4> bytes{'4', '2', 0, 0};

  polyglot::Parser parser{Frame{{}}, [](const polyglot::FrameData<Frame>& data)
  {
    CHECK(data.get<7>().value() == 42);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(bytes) == bytes.size());
}

TEST_CASE("parser reads fixed-width ASCII binary value field")
{
  using Binary = polyglot::codec::ascii::Binary<std::uint8_t>;
  using Frame = polyglot::Frame<polyglot::Field<8, polyglot::Value<std::uint8_t, size::Fixed<8>, Binary>>>;
  const std::array<std::uint8_t, 8> bytes{'0', '1', '0', '1', '0', '0', '1', '0'};

  polyglot::Parser parser{Frame{{}}, [](const polyglot::FrameData<Frame>& data)
  {
    CHECK(data.get<8>().value() == 82);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(bytes) == bytes.size());
}

TEST_CASE("parser exposes ASCII text values without copying")
{
  using Text = polyglot::codec::ascii::Text;
  static_assert(std::is_same_v<Text::ValueT, std::string_view>);

  using Frame = polyglot::Frame<polyglot::Field<9, polyglot::Value<std::string_view, size::Fixed<4>, Text>>>;
  const std::array<std::uint8_t, 4> valid{'O', 'K', 0, 0};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    static_assert(std::is_same_v<decltype(data.get<9>().value()), const std::string_view&>);
    CHECK(data.get<9>().value().compare("OK") == 0);
    CHECK(data.get<9>().value().data() == reinterpret_cast<const char*>(valid.data()));
    REQUIRE(data.get<9>().has_value());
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
