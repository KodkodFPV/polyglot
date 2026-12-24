#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

TEST_CASE("parser checksum follows its range")
{
  using after_bytes_type = polyglot::frame<polyglot::field<1, polyglot::bytes<size::fixed<2>>>, polyglot::checksum<std::uint8_t, 1, 0, 0, u8, checksum8>>;
  polyglot::parser after_bytes{after_bytes_type{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 3> valid{0x41, 0x42, 0x83};
  CHECK(after_bytes.process(valid) == valid.size());
  const std::array<std::uint8_t, 3> corrupt{0x41, 0x42, 0x82};
  CHECK(after_bytes.process(corrupt) == std::unexpected(polyglot::err::id::checksum_invalid));
  CHECK(after_bytes.process(std::span{valid}.first(2)) == std::unexpected(polyglot::err::id::frame_not_ready));
}

TEST_CASE("parser checksum precedes its range")
{
  using before_bytes_type = polyglot::frame<polyglot::checksum<std::uint8_t, 1, 1, 1, u8, checksum8>, polyglot::field<1, polyglot::bytes<size::fixed<2>>>>;
  polyglot::parser before_bytes{before_bytes_type{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 3> before_valid{0x83, 0x41, 0x42};
  CHECK(before_bytes.process(before_valid) == before_valid.size());
  const std::array<std::uint8_t, 3> before_corrupt{0x82, 0x41, 0x42};
  CHECK(before_bytes.process(before_corrupt) == std::unexpected(polyglot::err::id::checksum_invalid));
}

TEST_CASE("parser checksum includes local prefixes and terminators")
{
  // Physical bytes include the dynamic size prefix and terminated terminator.
  using physical_bytes = polyglot::frame<polyglot::field<1, polyglot::bytes<size::dynamic<1, u8>>>, polyglot::field<2, polyglot::bytes<size::terminated<','>>>, polyglot::checksum<std::uint8_t, 1, 0, 1, u8, checksum8>>;
  polyglot::parser physical{physical_bytes{{}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 6> physical_valid{2, 0x41, 0x42, 0x43, ',', 0xF4};
  CHECK(physical.process(physical_valid) == physical_valid.size());
  const std::array<std::uint8_t, 6> values_only_checksum{2, 0x41, 0x42, 0x43, ',', 0xC6};
  CHECK(physical.process(values_only_checksum) == std::unexpected(polyglot::err::id::checksum_invalid));
}
