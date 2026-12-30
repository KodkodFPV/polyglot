#include <catch2/catch_test_macros.hpp>

#include <polyglot/encoder.hpp>
#include <polyglot/codec/binary_integer_be.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

#include "checksum.hpp"
#include "written.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <expected>
#include <vector>

namespace size = polyglot::size;
using polyglot::set;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using byte_vector = std::vector<std::uint8_t>;

namespace
{
  using rest = polyglot::field<1, polyglot::bytes<size::implicit>>;
  using two_bytes = polyglot::field<1, polyglot::bytes<size::fixed<2>>>;

  constexpr std::array<std::uint8_t, 2> letters{0x41, 0x42};
}

TEST_CASE("encoder calculates a length and a checksum that cover each other")
{
  using frame = polyglot::frame<polyglot::length<1, 2, 1, u8>, rest, polyglot::checksum<std::uint8_t, 1, 0, 1, u8, checksum8>>;
  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<1>(letters)); }) == byte_vector{3, 0x41, 0x42, 0x86});
}

TEST_CASE("encoder counts a length that covers itself and the checksum")
{
  // The length counts all four fields. The checksum stands before the length and covers the other fields.
  using frame = polyglot::frame<polyglot::checksum<std::uint8_t, 1, 1, 2, u8, checksum8>, polyglot::length<0, 3, 2, polyglot::codec::bin::integer_be<std::uint16_t>>, two_bytes, polyglot::stop<3>>;
  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<1>(letters)); }) == byte_vector{0x89, 0, 6, 0x41, 0x42, 3});
}

TEST_CASE("encoder puts a checksum before its range")
{
  using frame = polyglot::frame<polyglot::checksum<std::uint8_t, 1, 1, 1, u8, checksum8>, two_bytes>;
  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<1>(letters)); }) == byte_vector{0x83, 0x41, 0x42});
}

TEST_CASE("encoder includes prefixes and terminators in the length and the checksum")
{
  using prefixed = polyglot::field<1, polyglot::bytes<size::dynamic<1, u8>>>;
  using terminated = polyglot::field<2, polyglot::bytes<size::terminated<','>>>;
  using frame = polyglot::frame<polyglot::length<1, 2, 1, u8>, prefixed, terminated, polyglot::checksum<std::uint8_t, 1, 1, 2, u8, checksum8>>;
  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<1>(letters), set<2>(std::array<std::uint8_t, 1>{0x43})); }) == byte_vector{5, 2, 0x41, 0x42, 0x43, ',', 0xF4});
}

TEST_CASE("encoder does not compare a checksum with the marker behind it")
{
  using frame = polyglot::frame<rest, polyglot::checksum<std::uint8_t, 1, 0, 0, u8, checksum8>, polyglot::stop<3>>;
  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<1>(std::array<std::uint8_t, 2>{1, 2})); }) == byte_vector{1, 2, 3, 3});
}

TEST_CASE("encoder reports a range that the length cannot state")
{
  using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, rest>;
  auto write = [](std::size_t count) { return write_bytes<frame>([&](auto& data) { return data.fill(set<1>(byte_vector(count, 0x41))); }); };

  CHECK(write(255));
  CHECK(write(256) == std::unexpected(polyglot::err::id::field_invalid_length));
  CHECK(write(300) == std::unexpected(polyglot::err::id::field_invalid_length));
}

TEST_CASE("encoder reports a checksum that does not fit its field")
{
  using decimal = polyglot::codec::ascii::decimal<std::uint8_t>;
  using frame = polyglot::frame<two_bytes, polyglot::checksum<std::uint8_t, 2, 0, 0, decimal, checksum8>>;
  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<1>(std::array<std::uint8_t, 2>{40, 2})); }) == byte_vector{40, 2, '4', '2'});
  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<1>(letters)); }) == std::unexpected(polyglot::err::id::checksum_invalid));
}

TEST_CASE("encoder needs exactly the room of a frame with calculated fields")
{
  using frame = polyglot::frame<polyglot::start<2>, polyglot::length<2, 2, 1, u8>, rest, polyglot::checksum<std::uint8_t, 1, 1, 2, u8, checksum8>, polyglot::stop<3>>;
  auto write = [](std::size_t room) { return write_bytes<frame>([](auto& data) { return data.fill(set<1>(letters)); }, room); };

  CHECK(write(6) == byte_vector{2, 2, 0x41, 0x42, 0x85, 3});
  for (std::size_t room = 0; room < 6; ++room)
    CHECK(write(room) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}
