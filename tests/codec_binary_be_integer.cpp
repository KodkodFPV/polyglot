#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/binary_integer_be.hpp>

#include <cstdint>
#include <cstddef>
#include <limits>
#include <initializer_list>
#include <array>
#include <span>
#include <expected>

using polyglot::codec::bin::integer_be;

template<typename T>
void big_endian_integer_round_trip()
{
  integer_be<T> codec;
  for (T value : {std::numeric_limits<T>::min(), T{0}, T{1}, std::numeric_limits<T>::max()})
  {
    std::array<std::uint8_t, sizeof(T)> bytes{};
    REQUIRE(codec.encode(value, bytes) == bytes.size());
    CHECK(codec.decode(bytes) == value);
  }
}

TEST_CASE("big endian integers round trip at full width in wire order")
{
  big_endian_integer_round_trip<std::uint8_t>();
  big_endian_integer_round_trip<std::int8_t>();
  big_endian_integer_round_trip<std::uint16_t>();
  big_endian_integer_round_trip<std::int16_t>();
  big_endian_integer_round_trip<std::uint32_t>();
  big_endian_integer_round_trip<std::int32_t>();
  big_endian_integer_round_trip<std::uint64_t>();
  big_endian_integer_round_trip<std::int64_t>();

  integer_be<std::uint32_t> unsigned32;
  std::array<std::uint8_t, 4> bytes{};
  REQUIRE(unsigned32.encode(0x12345678, bytes) == bytes.size());
  CHECK((bytes == std::array<std::uint8_t, 4>{0x12, 0x34, 0x56, 0x78}));
  CHECK(unsigned32.decode(bytes) == 0x12345678u);
}

TEST_CASE("big endian signed integers sign extend and reject narrow overflow")
{
  integer_be<std::int64_t> signed64;
  const std::array<std::uint8_t, 2> negative{0x80, 0x00};
  CHECK(signed64.decode(negative) == -32768);
  std::array<std::uint8_t, 1> narrow{0xA5};
  REQUIRE(signed64.encode(-128, narrow) == narrow.size());
  CHECK(narrow[0] == 0x80);
  CHECK(signed64.decode(narrow) == -128);
  CHECK(signed64.encode(127, narrow) == narrow.size());
  CHECK(signed64.encode(128, narrow) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(signed64.encode(-129, narrow) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(narrow[0] == 0x7F);
  CHECK(signed64.decode({}) == std::unexpected(polyglot::err::id::codec_invalid_size));
  CHECK(signed64.encode(1, std::span<std::uint8_t>{}) == std::unexpected(polyglot::err::id::codec_invalid_size));
  std::array<std::uint8_t, 9> oversized{};
  CHECK(signed64.decode(oversized) == std::unexpected(polyglot::err::id::codec_invalid_size));
  CHECK(signed64.encode(1, oversized) == std::unexpected(polyglot::err::id::codec_invalid_size));
}

TEST_CASE("big endian unsigned integers respect the maximum for every width")
{
  integer_be<std::uint64_t> unsigned64;
  for (std::size_t width = 1; width <= 8; ++width)
  {
    std::array<std::uint8_t, 8> wire{};
    auto slice = std::span{wire}.first(width);
    const auto max = width == 8 ? std::numeric_limits<std::uint64_t>::max() : (std::uint64_t{1} << (width * 8)) - 1;
    REQUIRE(unsigned64.encode(max, slice) == slice.size());
    CHECK(unsigned64.decode(slice) == max);
    if (width < 8)
      CHECK(unsigned64.encode(max + 1, slice) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  }
}

TEST_CASE("big endian integers state their largest value for every width")
{
  STATIC_REQUIRE(integer_be<std::uint8_t>::max_value(1) == 0xFF);
  STATIC_REQUIRE(integer_be<std::uint64_t>::max_value(7) == 0xFFFFFFFFFFFFFF);
  STATIC_REQUIRE(integer_be<std::uint64_t>::max_value(8) == std::numeric_limits<std::uint64_t>::max());
  STATIC_REQUIRE(integer_be<std::int16_t>::max_value(1) == 0x7F);
}
