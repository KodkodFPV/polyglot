#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <array>
#include <span>
#include <expected>

#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/binary_float_le.hpp>

namespace size = polyglot::size;

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
using U32 = polyglot::codec::bin::IntegerLE<std::uint32_t>;
using F32 = polyglot::codec::bin::FloatLE<float>;

TEST_CASE("schema accepts compatible codec widths")
{
  using Integer = polyglot::Frame<polyglot::Field<1, polyglot::Value<std::uint32_t, size::Fixed<3>, U32>>>;
  using Float = polyglot::Frame<polyglot::Field<2, polyglot::Value<float, size::Fixed<4>, F32>>>;
  using Dynamic = polyglot::Frame<polyglot::Field<3, polyglot::Bytes<size::Dynamic<1, U8>>>>;
  static_assert((polyglot::check::validate_structure(std::type_identity<Integer>{}), true));
  static_assert((polyglot::check::validate_structure(std::type_identity<Float>{}), true));
  static_assert((polyglot::check::validate_structure(std::type_identity<Dynamic>{}), true));
}

TEST_CASE("variable value width is checked during parsing")
{
  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Value<float, size::Dynamic<1, U8>, F32>>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get<1>() == 1.0f);
  }};
  const std::array<std::uint8_t, 4> invalid{3, 0, 0, 0};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::CodecInvalidSize));
  CHECK(calls == 0);
  const std::array<std::uint8_t, 5> valid{4, 0, 0, 0x80, 0x3F};
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 1);
}
