#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

#include <cstdint>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;

template<typename Codec>
concept dynamic_codec = requires { typename size::dynamic<1, Codec>; };

template<typename SizePolicy>
void check_invalid_size_prefix(std::span<const std::uint8_t> input)
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::bytes<SizePolicy>>>;
  polyglot::decoder decoder{frame{}, [](const auto&) { FAIL("invalid prefix must not deliver a frame"); }};
  CHECK(decoder.process(input) == std::unexpected(polyglot::err::id::field_invalid_length));
}

TEST_CASE("dynamic size policy rejects signed size codecs")
{
  using i8 = polyglot::codec::bin::integer_le<std::int8_t>;
  STATIC_REQUIRE_FALSE(dynamic_codec<i8>);
}

TEST_CASE("decoder rejects overflowing dynamic extents")
{
  using u64 = polyglot::codec::bin::integer_le<std::uint64_t>;
  const std::array<std::uint8_t, 8> input{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  check_invalid_size_prefix<size::dynamic<8, u64>>(input);
}

TEST_CASE("decoder reports dynamic prefix codec failure as invalid length")
{
  using decimal = polyglot::codec::ascii::decimal<std::uint8_t>;
  const std::array<std::uint8_t, 1> input{'x'};
  check_invalid_size_prefix<size::dynamic<1, decimal>>(input);
}
