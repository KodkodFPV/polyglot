#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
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

TEST_CASE("parser Checksum covers physical Enum bytes after variable-width fields")
{
  using Fixed = polyglot::Field<1, polyglot::Enum<int, size::Fixed<3>, polyglot::CaseByte<1, 'A'>>>;
  using Dynamic = polyglot::Field<2, polyglot::Enum<int, size::Dynamic<1, U8>, polyglot::CaseByte<2, 'A', 'B'>>>;
  using Terminated = polyglot::Field<3, polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<3, 'C'>>>;
  using Frame = polyglot::Frame<polyglot::Start<'$'>, polyglot::Field<9, polyglot::Bytes<size::Dynamic<1, U8>>>, polyglot::Checksum<std::uint8_t, 1, 3, 5, U8, checksum8>, Fixed, Dynamic, Terminated, polyglot::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<1>().value() == 1);
    CHECK(data.get<2>().value() == 2);
    CHECK(data.get<3>().value() == 3);
  }};
  // Padding, the local prefix and the terminator all count toward the checksum range.
  constexpr std::array<std::uint8_t, 8> covered{'A', 0, 0, 2, 'A', 'B', 'C', ';'};
  constexpr std::array<std::uint8_t, 4> values{'A', 'A', 'B', 'C'};
  const std::array<std::uint8_t, 13> frame{'$', 1, 0xEE, checksum8(covered), 'A', 0, 0, 2, 'A', 'B', 'C', ';', '!'};
  auto wrong = frame;
  wrong[3] = checksum8(values);
  CHECK(parser.process(wrong) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
  CHECK(calls == 0);
  CHECK(parser.process(frame) == frame.size());
  CHECK(calls == 1);
}

TEST_CASE("parser Checksum accepts an empty Enum range in a nonempty frame")
{
  using Status = polyglot::Field<1, polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<0>>>;
  using Frame = polyglot::Frame<Status, polyglot::Checksum<std::uint8_t, 1, 0, 0, U8, checksum8>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) { ++calls; CHECK(data.get<1>().value() == 0); }};
  const std::array<std::uint8_t, 2> invalid{';', 0};
  const std::array<std::uint8_t, 2> valid{';', ';'};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
  CHECK(calls == 0);
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 1);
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

TEST_CASE("parser Checksum includes the start marker")
{
  using IncludesStart = polyglot::Frame<polyglot::Start<0x02>, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>, polyglot::Checksum<std::uint8_t, 1, 0, 1, U8, checksum8>>;
  polyglot::Parser includes_start{IncludesStart{{}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 4> includes_start_valid{0x02, 0x41, 0x42, 0x85};
  CHECK(includes_start.process(includes_start_valid) == includes_start_valid.size());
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
