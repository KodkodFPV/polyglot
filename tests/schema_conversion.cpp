#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>
#include <polyglot/codec/binary_float_be.hpp>
#include <polyglot/codec/binary_integer_be.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <string_view>
#include <span>
#include <expected>

namespace size = polyglot::size;
namespace err = polyglot::err;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using u16_be = polyglot::codec::bin::integer_be<std::uint16_t>;
using decimal = polyglot::codec::ascii::decimal<std::uint8_t>;

using rest = polyglot::bytes<size::implicit>;

template<typename SizePolicy>
using state = polyglot::enumeration<int, SizePolicy, polyglot::case_str<1, "A">, polyglot::case_str<2, "OK">>;

template<std::size_t N, typename Codec>
using length = polyglot::length<0, 0, N, Codec>;

template<std::size_t N, typename Codec>
using checksum = polyglot::checksum<std::uint8_t, N, 0, 0, Codec, checksum8>;

TEST_CASE("a value converts in both directions")
{
  using number = polyglot::value<std::uint16_t, size::fixed<2>, u16_be>;

  std::array<std::uint8_t, 2> output{};
  CHECK(number::encode(258, output) == 2);
  CHECK(output == std::array<std::uint8_t, 2>{0x01, 0x02});
  CHECK(number::decode(output) == 258);
}

TEST_CASE("bytes convert in both directions")
{
  const std::array<std::uint8_t, 2> input{0x41, 0x42};

  std::array<std::uint8_t, 2> output{};
  CHECK(rest::encode(input, output) == 2);
  CHECK(output == input);

  const auto decoded = rest::decode(output);
  REQUIRE(decoded);
  CHECK(decoded->data() == output.data());
  CHECK(decoded->size() == output.size());
}

TEST_CASE("an enumeration converts in both directions")
{
  std::array<std::uint8_t, 2> output{};
  CHECK(state<size::implicit>::encode(2, output) == 2);
  CHECK(output == std::array<std::uint8_t, 2>{'O', 'K'});
  CHECK(state<size::implicit>::decode(output) == 2);
}

TEST_CASE("length and checksum convert in both directions")
{
  std::array<std::uint8_t, 2> size{};
  CHECK(length<2, decimal>::encode(42, size) == 2);
  CHECK(size == std::array<std::uint8_t, 2>{'4', '2'});
  CHECK(length<2, decimal>::decode(size) == 42);

  std::array<std::uint8_t, 1> sum{};
  CHECK(checksum<1, u8>::encode(42, sum) == 1);
  CHECK(sum == std::array<std::uint8_t, 1>{0x2A});
  CHECK(checksum<1, u8>::decode(sum) == 42);
}

TEST_CASE("a field converts like its element")
{
  using name = polyglot::field<1, polyglot::value<std::string_view, size::implicit, polyglot::codec::ascii::text>>;

  std::array<std::uint8_t, 2> output{};
  CHECK(name::encode("OK", output) == 2);
  CHECK(name::decode(output) == "OK");
}

TEST_CASE("markers write their sequence and leave the bytes behind it")
{
  using bytes = std::array<std::uint8_t, 3>;

  bytes start{'?', '?', '?'};
  CHECK(polyglot::start<0xAA, 0x55>::encode(start) == 2);
  CHECK(start == bytes{0xAA, 0x55, '?'});
  CHECK(polyglot::start<0xAA, 0x55>::decode(std::span{start}.first(2)));

  bytes stop{'?', '?', '?'};
  CHECK(polyglot::stop<0x03>::encode(stop) == 1);
  CHECK(stop == bytes{0x03, '?', '?'});
  CHECK(polyglot::stop<0x03>::decode(std::span{stop}.first(1)));

  bytes delimiter{'?', '?', '?'};
  CHECK(polyglot::delimiter<0x0D, 0x0A>::encode(delimiter) == 2);
  CHECK(delimiter == bytes{0x0D, 0x0A, '?'});
  CHECK(polyglot::delimiter<0x0D, 0x0A>::decode(std::span{delimiter}.first(2)));
}

TEST_CASE("a fixed field fills the bytes behind its value with zeros")
{
  using bytes = std::array<std::uint8_t, 6>;

  bytes output{'?', '?', '?', '?', '?', '?'};
  CHECK(state<size::fixed<4>>::encode(2, output) == 4);
  CHECK(output == bytes{'O', 'K', 0, 0, '?', '?'});
  CHECK(state<size::fixed<4>>::decode(std::span{output}.first(4)) == 2);

  using number = polyglot::value<std::uint8_t, size::fixed<4>, decimal>;
  output.fill('?');
  CHECK(number::encode(42, output) == 4);
  CHECK(output == bytes{'4', '2', 0, 0, '?', '?'});
  CHECK(number::decode(std::span{output}.first(4)) == 42);

  output.fill('?');
  CHECK(length<3, decimal>::encode(5, output) == 3);
  CHECK(output == bytes{'5', 0, 0, '?', '?', '?'});
  CHECK(length<3, decimal>::decode(std::span{output}.first(3)) == 5);

  output.fill('?');
  CHECK(checksum<3, decimal>::encode(5, output) == 3);
  CHECK(output == bytes{'5', 0, 0, '?', '?', '?'});
  CHECK(checksum<3, decimal>::decode(std::span{output}.first(3)) == 5);
}

TEST_CASE("a fixed field gives its codec exactly its width")
{
  using number = polyglot::value<std::uint16_t, size::fixed<2>, u16_be>;
  using narrow = polyglot::value<std::uint16_t, size::fixed<1>, u16_be>;
  using bytes = std::array<std::uint8_t, 4>;

  bytes output{'?', '?', '?', '?'};
  CHECK(number::encode(258, output) == 2);
  CHECK(output == bytes{0x01, 0x02, '?', '?'});

  output.fill('?');
  CHECK(narrow::encode(255, output) == 1);
  CHECK(output == bytes{0xFF, '?', '?', '?'});
  CHECK(narrow::encode(256, output) == std::unexpected(err::codec::value_out_of_range));
}

TEST_CASE("a text of an open size reports a missing room")
{
  using name = polyglot::value<std::string_view, size::implicit, polyglot::codec::ascii::text>;

  std::array<std::uint8_t, 2> output{};
  CHECK(name::encode("abc", output) == std::unexpected(err::codec::output_buffer_too_small));
  CHECK(name::encode("ab", output) == 2);
}

TEST_CASE("a value does not write beyond its fixed field")
{
  using name = polyglot::value<std::string_view, size::fixed<4>, polyglot::codec::ascii::text>;

  std::array<std::uint8_t, 8> output{};
  CHECK(name::encode("HELL", output) == 4);
  CHECK(name::encode("HELLO", output) == std::unexpected(err::codec::output_buffer_too_small));
  CHECK(output[4] == 0);
}

TEST_CASE("bytes leave the bytes behind them")
{
  const std::array<std::uint8_t, 2> input{0x41, 0x42};

  std::array<std::uint8_t, 3> output{'?', '?', '?'};
  CHECK(rest::encode(input, output) == 2);
  CHECK(output == std::array<std::uint8_t, 3>{0x41, 0x42, '?'});
}

TEST_CASE("a field reports the value bytes that it rejects")
{
  const std::array<std::uint8_t, 1> input{'x'};

  CHECK(polyglot::start<'a'>::decode(input) == std::unexpected(err::field::invalid_start));
  CHECK(polyglot::stop<'a'>::decode(input) == std::unexpected(err::field::invalid_stop));
  CHECK(polyglot::delimiter<'a'>::decode(input) == std::unexpected(err::field::invalid_delimiter));
  CHECK(state<size::implicit>::decode(input) == std::unexpected(err::field::invalid_enum));
  CHECK(length<1, decimal>::decode(input) == std::unexpected(err::codec::invalid_character));
  CHECK(checksum<1, decimal>::decode(input) == std::unexpected(err::codec::invalid_character));
}

TEST_CASE("an enumeration does not write a value without a case")
{
  std::array<std::uint8_t, 4> output{};
  CHECK(state<size::implicit>::encode(3, output) == std::unexpected(err::field::invalid_enum));
}

TEST_CASE("a length does not write a size that it cannot state")
{
  std::array<std::uint8_t, 2> output{};
  CHECK(length<1, u8>::encode(255, std::span{output}.first(1)) == 1);
  CHECK(length<1, u8>::encode(256, std::span{output}.first(1)) == std::unexpected(err::field::invalid_length));
  CHECK(length<2, decimal>::encode(99, output) == 2);
  CHECK(length<2, decimal>::encode(100, output) == std::unexpected(err::codec::output_buffer_too_small));
}

TEST_CASE("a checksum does not write a value that does not fit")
{
  std::array<std::uint8_t, 2> output{};
  CHECK(checksum<2, decimal>::encode(99, output) == 2);
  CHECK(checksum<2, decimal>::encode(100, output) == std::unexpected(err::codec::output_buffer_too_small));
}

TEST_CASE("bytes of a fixed size are not padded or cut")
{
  using four = polyglot::bytes<size::fixed<4>>;

  const std::array<std::uint8_t, 5> input{1, 2, 3, 4, 5};
  std::array<std::uint8_t, 8> output{};
  CHECK(four::encode(std::span{input}.first(4), output) == 4);
  CHECK(four::encode(std::span{input}.first(2), output) == std::unexpected(err::field::invalid_size));
  CHECK(four::encode(input, output) == std::unexpected(err::field::invalid_size));
}

TEST_CASE("a field needs room for its bytes")
{
  const std::array<std::uint8_t, 2> input{0x41, 0x42};

  std::array<std::uint8_t, 1> output{};
  CHECK(polyglot::start<0xAA, 0x55>::encode(output) == std::unexpected(err::field::output_buffer_too_small));
  CHECK(polyglot::stop<0xAA, 0x55>::encode(output) == std::unexpected(err::field::output_buffer_too_small));
  CHECK(polyglot::delimiter<0xAA, 0x55>::encode(output) == std::unexpected(err::field::output_buffer_too_small));
  CHECK(state<size::implicit>::encode(2, output) == std::unexpected(err::field::output_buffer_too_small));
  CHECK(rest::encode(input, output) == std::unexpected(err::field::output_buffer_too_small));
}

TEST_CASE("a fixed field needs room for its whole width")
{
  using number = polyglot::value<std::uint16_t, size::fixed<2>, u16_be>;

  std::array<std::uint8_t, 1> output{'?'};
  CHECK(number::encode(1, output) == std::unexpected(err::field::output_buffer_too_small));
  CHECK(state<size::fixed<4>>::encode(1, output) == std::unexpected(err::field::output_buffer_too_small));
  CHECK(length<2, decimal>::encode(1, output) == std::unexpected(err::field::output_buffer_too_small));
  CHECK(checksum<2, decimal>::encode(1, output) == std::unexpected(err::field::output_buffer_too_small));
  CHECK(output[0] == '?');
}

TEST_CASE("a size prefix converts in both directions")
{
  using bytes = std::array<std::uint8_t, 4>;

  bytes output{'?', '?', '?', '?'};
  CHECK(size::dynamic<2, u16_be>::encode(258, output) == 2);
  CHECK(output == bytes{0x01, 0x02, '?', '?'});
  CHECK(size::dynamic<2, u16_be>::decode(std::span{output}.first(2)) == 258);

  output.fill('?');
  CHECK(size::dynamic<3, decimal>::encode(5, output) == 3);
  CHECK(output == bytes{'5', 0, 0, '?'});
  CHECK(size::dynamic<3, decimal>::decode(std::span{output}.first(3)) == 5);
}

TEST_CASE("a size prefix reports a size that it cannot state")
{
  std::array<std::uint8_t, 2> output{};
  CHECK(size::dynamic<1, u8>::encode(256, output) == std::unexpected(err::field::invalid_length));
  CHECK(size::dynamic<2, decimal>::encode(100, output) == std::unexpected(err::codec::output_buffer_too_small));
  CHECK(size::dynamic<2, u16_be>::encode(1, std::span{output}.first(1)) == std::unexpected(err::field::output_buffer_too_small));
}

TEST_CASE("a size prefix rejects bytes without a usable size")
{
  using u64 = polyglot::codec::bin::integer_le<std::uint64_t>;

  CHECK(size::dynamic<1, decimal>::decode(std::array<std::uint8_t, 1>{'x'}) == std::unexpected(err::codec::invalid_character));

  std::array<std::uint8_t, 8> largest{};
  largest.fill(0xFF);
  CHECK(size::dynamic<8, u64>::decode(largest) == std::unexpected(err::field::invalid_length));
}

template<typename SizePolicy>
void check_open_value()
{
  using number = polyglot::value<std::uint16_t, SizePolicy, u16_be>;
  using bytes = std::array<std::uint8_t, 4>;

  bytes output{'?', '?', '?', '?'};
  CHECK(number::encode(5, output) == 2);
  CHECK(output == bytes{0x00, 0x05, '?', '?'});

  output.fill('?');
  CHECK(number::encode(5, std::span{output}.first(1)) == std::unexpected(err::field::output_buffer_too_small));
  CHECK(number::encode(5, {}) == std::unexpected(err::field::output_buffer_too_small));
  CHECK(output == bytes{'?', '?', '?', '?'});
}

TEST_CASE("a binary value takes its encoded size under every open size")
{
  check_open_value<size::implicit>();
  check_open_value<size::terminated<'!'>>();
  check_open_value<size::dynamic<1, u8>>();

  using real = polyglot::value<float, size::implicit, polyglot::codec::bin::float_be<float>>;

  std::array<std::uint8_t, 6> output{'?', '?', '?', '?', '?', '?'};
  CHECK(real::encode(1.0f, output) == 4);
  CHECK(output == std::array<std::uint8_t, 6>{0x3F, 0x80, 0x00, 0x00, '?', '?'});
}

TEST_CASE("missing room is reported before a value that does not fit")
{
  std::array<std::uint8_t, 1> output{};
  for (const std::size_t count : {100u, 300u})
  {
    CHECK(length<2, decimal>::encode(count, output) == std::unexpected(err::field::output_buffer_too_small));
    CHECK(size::dynamic<2, decimal>::encode(count, output) == std::unexpected(err::field::output_buffer_too_small));
  }

  CHECK(checksum<2, decimal>::encode(100, output) == std::unexpected(err::field::output_buffer_too_small));
}
