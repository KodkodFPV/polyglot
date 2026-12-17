#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/binary_float_le.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>
#include <expected>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
using F32 = polyglot::codec::bin::FloatLE<float>;

struct CodecWithoutWidthCheck
{
  using ValueT = std::uint8_t;

  std::expected<std::uint8_t, polyglot::err::ID> decode(std::span<const std::uint8_t> bytes) const noexcept
  {
    if (bytes.empty())
      return std::unexpected(polyglot::err::ID::CodecInvalidSize);
    return bytes[0];
  }
};

TEST_CASE("schema checks the configured widths of Length Checksum and Value")
{
  using Valid = polyglot::schema::Frame<field::Value<std::uint8_t, 1, size::Fixed<1>, U8>, field::Bytes<1, size::Fixed<0>>>;
  polyglot::Parser valid{Valid{{}, {}}, [](const auto&) {}};
  CHECK(valid.ok());
  CHECK(!valid.error());

  using BadLength = polyglot::schema::Frame<field::Length<1, 1, 2, U8>, field::Bytes<1, size::Remaining>>;
  polyglot::Parser bad_length{BadLength{{}, {}}, [](const auto&) {}};
  CHECK(!bad_length.ok());
  CHECK(bad_length.error() == polyglot::err::ID::CodecInvalidSize);

  using BadChecksum = polyglot::schema::Frame<field::Bytes<1, size::Fixed<1>>, field::Checksum<0, 0, 2, std::uint8_t, U8, checksum8>>;
  polyglot::Parser bad_checksum{BadChecksum{{}, {}}, [](const auto&) {}};
  CHECK(!bad_checksum.ok());
  CHECK(bad_checksum.error() == polyglot::err::ID::CodecInvalidSize);

  using BadValue = polyglot::schema::Frame<field::Value<float, 1, size::Fixed<3>, F32>>;
  polyglot::Parser bad_value{BadValue{{}}, [](const auto&) {}};
  CHECK(!bad_value.ok());
  CHECK(bad_value.error() == polyglot::err::ID::CodecInvalidSize);
}

TEST_CASE("schema rejects invalid Dynamic prefix widths for Bytes and Value")
{
  using BadDynamicBytes = polyglot::schema::Frame<field::Bytes<1, size::Dynamic<2, U8>>>;
  polyglot::Parser bad_dynamic_bytes{BadDynamicBytes{{}}, [](const auto&) {}};
  CHECK(!bad_dynamic_bytes.ok());
  CHECK(bad_dynamic_bytes.error() == polyglot::err::ID::CodecInvalidSize);

  using BadDynamicValue = polyglot::schema::Frame<field::Value<float, 1, size::Dynamic<2, U8>, F32>>;
  polyglot::Parser bad_dynamic_value{BadDynamicValue{{}}, [](const auto&) {}};
  CHECK(!bad_dynamic_value.ok());
  CHECK(bad_dynamic_value.error() == polyglot::err::ID::CodecInvalidSize);
}

TEST_CASE("schema accepts compatible and unrestricted value codecs")
{
  using ValidFloat = polyglot::schema::Frame<field::Value<float, 1, size::Fixed<4>, F32>>;
  polyglot::Parser valid_float{ValidFloat{{}}, [](const auto&) {}};
  CHECK(valid_float.ok());

  using UnrestrictedCodec = polyglot::schema::Frame<field::Value<std::uint8_t, 2, size::Fixed<3>, CodecWithoutWidthCheck>>;
  polyglot::Parser unrestricted{UnrestrictedCodec{{}}, [](const polyglot::schema::FrameData<UnrestrictedCodec>& data)
  {
    CHECK(data.get_value<2>() == 0x41);
  }};
  REQUIRE(unrestricted.ok());
  const std::array<std::uint8_t, 3> unrestricted_bytes{0x41, 0x42, 0x43};
  CHECK(unrestricted.process(unrestricted_bytes) == unrestricted_bytes.size());
}

TEST_CASE("schema validates fixed codec widths and defers variable value widths")
{
  using U32 = polyglot::codec::bin::IntegerLE<std::uint32_t>;
  using Narrow = polyglot::schema::Frame<field::Value<std::uint32_t, 1, size::Fixed<3>, U32>>;
  using Empty = polyglot::schema::Frame<field::Value<std::uint32_t, 1, size::Fixed<0>, U32>>;
  using Oversized = polyglot::schema::Frame<field::Value<std::uint32_t, 1, size::Fixed<5>, U32>>;
  static_assert(!polyglot::schema::check::validate_config(Narrow{{}}));
  static_assert(polyglot::schema::check::validate_config(Empty{{}}) == polyglot::err::ID::CodecInvalidSize);
  static_assert(polyglot::schema::check::validate_config(Oversized{{}}) == polyglot::err::ID::CodecInvalidSize);

  using Dynamic = polyglot::schema::Frame<field::Value<float, 1, size::Dynamic<1, U8>, F32>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Dynamic{{}}, [&](const polyglot::schema::FrameData<Dynamic>& data)
  {
    ++calls;
    CHECK(data.get_value<1>() == 1.0f);
  }};
  REQUIRE(parser.ok());
  CHECK_FALSE(parser.error());
  const std::array<std::uint8_t, 4> invalid{3, 0, 0, 0};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::CodecInvalidSize));
  CHECK(calls == 0);
  CHECK(parser.ok());
  CHECK_FALSE(parser.error());
  const std::array<std::uint8_t, 5> valid{4, 0, 0, 0x80, 0x3F};
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 1);
}

TEST_CASE("enum dynamic size prefixes validate codec width")
{
  struct NoWidthCheck {};
  using Valid = polyglot::schema::Frame<field::Enum<int, 1, size::Dynamic<1, U8>, field::Case<0, 'A'>>>;
  using Invalid = polyglot::schema::Frame<field::Enum<int, 1, size::Dynamic<2, U8>, field::Case<0, 'A'>>>;
  using Unrestricted = polyglot::schema::Frame<field::Enum<int, 1, size::Dynamic<2, NoWidthCheck>, field::Case<0, 'A'>>>;

  CHECK_FALSE(polyglot::schema::check::validate_config(Valid{{}}).has_value());
  CHECK(polyglot::schema::check::validate_config(Invalid{{}}) == polyglot::err::ID::CodecInvalidSize);
  CHECK_FALSE(polyglot::schema::check::validate_config(Unrestricted{{}}).has_value());
}
