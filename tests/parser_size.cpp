#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

#include <cstdint>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

template<typename Codec>
concept DynamicCodec = requires { typename size::Dynamic<1, Codec>; };

template<typename SizePolicy>
void check_invalid_size_prefix(std::span<const std::uint8_t> input)
{
  SECTION("Bytes")
  {
    using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<SizePolicy>>>;
    polyglot::Parser parser{Frame{{}}, [](const auto&) { FAIL("invalid prefix must not deliver a frame"); }};
    REQUIRE(parser.ok());
    CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  }
  SECTION("Value")
  {
    using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Value<std::uint8_t, SizePolicy, U8>>>;
    polyglot::Parser parser{Frame{{}}, [](const auto&) { FAIL("invalid prefix must not deliver a frame"); }};
    REQUIRE(parser.ok());
    CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  }
  SECTION("Enum")
  {
    using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Enum<int, SizePolicy, polyglot::CaseByte<1, 'A'>>>>;
    polyglot::Parser parser{Frame{{}}, [](const auto&) { FAIL("invalid prefix must not deliver a frame"); }};
    REQUIRE(parser.ok());
    CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  }
}

TEST_CASE("dynamic size policy rejects signed size codecs")
{
  using I8 = polyglot::codec::bin::IntegerLE<std::int8_t>;
  STATIC_REQUIRE_FALSE(DynamicCodec<I8>);
}

TEST_CASE("parser rejects overflowing dynamic extents for Bytes Value and Enum")
{
  using U64 = polyglot::codec::bin::IntegerLE<std::uint64_t>;
  const std::array<std::uint8_t, 8> input{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  check_invalid_size_prefix<size::Dynamic<8, U64>>(input);
}

TEST_CASE("parser reports dynamic prefix codec failure as invalid length")
{
  using Decimal = polyglot::codec::ascii::Decimal<std::uint8_t>;
  const std::array<std::uint8_t, 1> input{'x'};
  check_invalid_size_prefix<size::Dynamic<1, Decimal>>(input);
}
