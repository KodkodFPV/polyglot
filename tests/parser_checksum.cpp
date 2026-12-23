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

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

TEST_CASE("parser Checksum follows its range")
{
  using AfterBytes = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>, polyglot::Checksum<std::uint8_t, 1, 0, 0, U8, checksum8>>;
  polyglot::Parser after_bytes{AfterBytes{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 3> valid{0x41, 0x42, 0x83};
  CHECK(after_bytes.process(valid) == valid.size());
  const std::array<std::uint8_t, 3> corrupt{0x41, 0x42, 0x82};
  CHECK(after_bytes.process(corrupt) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
  CHECK(after_bytes.process(std::span{valid}.first(2)) == std::unexpected(polyglot::err::ID::FrameNotReady));
}

TEST_CASE("parser Checksum precedes its range")
{
  using BeforeBytes = polyglot::Frame<polyglot::Checksum<std::uint8_t, 1, 1, 1, U8, checksum8>, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>>;
  polyglot::Parser before_bytes{BeforeBytes{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 3> before_valid{0x83, 0x41, 0x42};
  CHECK(before_bytes.process(before_valid) == before_valid.size());
  const std::array<std::uint8_t, 3> before_corrupt{0x82, 0x41, 0x42};
  CHECK(before_bytes.process(before_corrupt) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
}

TEST_CASE("parser Checksum includes local prefixes and terminators")
{
  // Physical bytes include the Dynamic size prefix and Terminated terminator.
  using PhysicalBytes = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Dynamic<1, U8>>>, polyglot::Field<2, polyglot::Bytes<size::Terminated<','>>>, polyglot::Checksum<std::uint8_t, 1, 0, 1, U8, checksum8>>;
  polyglot::Parser physical{PhysicalBytes{{}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 6> physical_valid{2, 0x41, 0x42, 0x43, ',', 0xF4};
  CHECK(physical.process(physical_valid) == physical_valid.size());
  const std::array<std::uint8_t, 6> values_only_checksum{2, 0x41, 0x42, 0x43, ',', 0xC6};
  CHECK(physical.process(values_only_checksum) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
}
