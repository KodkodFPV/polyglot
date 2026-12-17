#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/binary_integer_be.hpp>
#include <polyglot/codec/binary_float_le.hpp>
#include <polyglot/codec/binary_float_be.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_hexadecimal.hpp>
#include <polyglot/codec/ascii_binary.hpp>
#include <polyglot/codec/ascii_float.hpp>
#include <polyglot/codec/ascii_text.hpp>
#include <polyglot/version.hpp>

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <array>
#include <string_view>
#include <span>
#include <optional>
#include <expected>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

static_assert(std::string_view{polyglot::version::str()} == POLYGLOT_PROJECT_VERSION);
static_assert(polyglot::version::major() == POLYGLOT_PROJECT_VERSION_MAJOR);
static_assert(polyglot::version::minor() == POLYGLOT_PROJECT_VERSION_MINOR);
static_assert(polyglot::version::patch() == POLYGLOT_PROJECT_VERSION_PATCH);
static_assert(polyglot::version::tweak() == POLYGLOT_PROJECT_VERSION_TWEAK);

template<typename Codec>
consteval bool codec_contract()
{
  using T = typename Codec::ValueT;
  static_assert(std::is_same_v<decltype(Codec{}.decode(std::declval<std::span<const std::uint8_t>>())), std::expected<T, polyglot::err::ID>>);
  static_assert(std::is_same_v<decltype(Codec{}.encode(std::declval<T>(), std::declval<std::span<std::uint8_t>>())), std::optional<polyglot::err::ID>>);
  return true;
}

static_assert(codec_contract<polyglot::codec::bin::IntegerLE<std::int64_t>>());
static_assert(codec_contract<polyglot::codec::bin::IntegerBE<std::uint64_t>>());
static_assert(codec_contract<polyglot::codec::bin::FloatLE<double>>());
static_assert(codec_contract<polyglot::codec::bin::FloatBE<float>>());
static_assert(codec_contract<polyglot::codec::ascii::Decimal<int>>());
static_assert(codec_contract<polyglot::codec::ascii::Hexadecimal<int>>());
static_assert(codec_contract<polyglot::codec::ascii::Binary<std::uint8_t>>());
static_assert(codec_contract<polyglot::codec::ascii::Float<float>>());
static_assert(codec_contract<polyglot::codec::ascii::Text>());

TEST_CASE("Parser deduction and FrameData contracts instantiate together")
{
  using Status = field::Enum<int, 7, size::LongestMatch, field::Case<1, 'A'>, field::Case<2, 'A', 'B'>>;
  using Frame = polyglot::schema::Frame<field::Bytes<7, size::Fixed<1>>, field::Value<std::uint8_t, 7, size::Fixed<1>, U8>, Status>;
  using Data = polyglot::schema::FrameData<Frame>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const Data& data) {
    ++calls;
    CHECK(data.get_bytes<7>().size() == 1);
    CHECK(data.get_value<7>() == 9);
    CHECK(data.get_enum<7>() == 2);
  }};
  static_assert(!std::is_copy_constructible_v<decltype(parser)>);
  static_assert(!std::is_copy_assignable_v<decltype(parser)>);
  static_assert(!std::is_move_constructible_v<decltype(parser)>);
  static_assert(!std::is_move_assignable_v<decltype(parser)>);
  static_assert(std::is_same_v<decltype(parser.process({})), std::expected<std::size_t, polyglot::err::ID>>);
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 4> input{0xFF, 9, 'A', 'B'};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}
