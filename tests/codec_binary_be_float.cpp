#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/binary_float_be.hpp>

#include <cstdint>
#include <bit>
#include <array>
#include <expected>

using polyglot::codec::bin::float_be;

template<typename T, typename Bits>
void big_endian_float_round_trip(Bits pattern)
{
  float_be<T> codec;
  const T value = std::bit_cast<T>(pattern);
  std::array<std::uint8_t, sizeof(T)> bytes{};
  REQUIRE(codec.encode(value, bytes) == bytes.size());
  const auto decoded = codec.decode(bytes);
  REQUIRE(decoded);
  CHECK(std::bit_cast<Bits>(*decoded) == pattern);
}

TEST_CASE("big endian float encodes IEEE 754 bytes and preserves special values")
{
  static_assert(float_be<float>::accepts_size(4));
  static_assert(!float_be<float>::accepts_size(3));
  static_assert(float_be<double>::accepts_size(8));

  float_be<float> float_codec;
  std::array<std::uint8_t, 4> bytes{};
  REQUIRE(float_codec.encode(1.0f, bytes) == bytes.size());
  CHECK((bytes == std::array<std::uint8_t, 4>{0x3F, 0x80, 0x00, 0x00}));
  CHECK(float_codec.decode(bytes) == 1.0f);
  float_be<double> double_codec;
  std::array<std::uint8_t, 8> double_bytes{};
  REQUIRE(double_codec.encode(1.0, double_bytes) == double_bytes.size());
  CHECK((double_bytes == std::array<std::uint8_t, 8>{0x3F, 0xF0, 0, 0, 0, 0, 0, 0}));
  CHECK(double_codec.decode(double_bytes) == 1.0);
  big_endian_float_round_trip<float>(std::uint32_t{0x80000000});
  big_endian_float_round_trip<float>(std::uint32_t{0x7F800000});
  big_endian_float_round_trip<float>(std::uint32_t{0x7FC12345});
  big_endian_float_round_trip<double>(std::uint64_t{0x7FF8123456789ABC});
}

TEST_CASE("big endian float rejects short and oversized buffers")
{
  float_be<float> float_codec;
  std::array<std::uint8_t, 3> short_bytes{0xA5, 0xA5, 0xA5};
  CHECK(float_codec.decode(short_bytes) == std::unexpected(polyglot::err::id::codec_invalid_size));
  CHECK(float_codec.encode(1.0f, short_bytes) == std::unexpected(polyglot::err::id::codec_invalid_size));
  CHECK((short_bytes == std::array<std::uint8_t, 3>{0xA5, 0xA5, 0xA5}));
  std::array<std::uint8_t, 5> oversized{};
  CHECK(float_codec.decode(oversized) == std::unexpected(polyglot::err::id::codec_invalid_size));
  CHECK(float_codec.encode(1.0f, oversized) == std::unexpected(polyglot::err::id::codec_invalid_size));
  float_be<double> double_codec;
  std::array<std::uint8_t, 9> long_double{};
  CHECK(double_codec.decode(oversized) == std::unexpected(polyglot::err::id::codec_invalid_size));
  CHECK(double_codec.encode(1.0, oversized) == std::unexpected(polyglot::err::id::codec_invalid_size));
  CHECK(double_codec.decode(long_double) == std::unexpected(polyglot::err::id::codec_invalid_size));
  CHECK(double_codec.encode(1.0, long_double) == std::unexpected(polyglot::err::id::codec_invalid_size));
}
