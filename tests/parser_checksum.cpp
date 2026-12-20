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
  REQUIRE(after_bytes.ok());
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
  using Matching = polyglot::Field<4, polyglot::Enum<int, size::LongestMatch, polyglot::CaseByte<4, 'D'>, polyglot::CaseByte<5, 'D', 'E'>>>;
  using Frame = polyglot::Frame<polyglot::Start<'$'>, polyglot::Field<9, polyglot::Bytes<size::Dynamic<1, U8>>>, polyglot::Checksum<std::uint8_t, 1, 3, 6, U8, checksum8>, Fixed, Dynamic, Terminated, Matching, polyglot::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<4>().value() == (calls == 1 ? 4 : 5));
  }};
  REQUIRE(parser.ok());
  constexpr std::array<std::uint8_t, 9> covered{'A', 0, 0, 2, 'A', 'B', 'C', ';', 'D'};
  constexpr std::array<std::uint8_t, 5> values{'A', 'A', 'B', 'C', 'D'};
  const std::array<std::uint8_t, 14> first{'$', 1, 0xEE, checksum8(covered), 'A', 0, 0, 2, 'A', 'B', 'C', ';', 'D', '!'};
  auto wrong = first;
  wrong[3] = checksum8(values);
  CHECK(parser.process(wrong) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
  CHECK(calls == 0);
  CHECK(parser.process(first) == first.size());
  constexpr std::array<std::uint8_t, 10> longer{'A', 0, 0, 2, 'A', 'B', 'C', ';', 'D', 'E'};
  const std::array<std::uint8_t, 15> second{'$', 1, 0xEE, checksum8(longer), 'A', 0, 0, 2, 'A', 'B', 'C', ';', 'D', 'E', '!'};
  CHECK(parser.process(second) == second.size());
  CHECK(calls == 2);
}

TEST_CASE("parser Checksum covers only the selected ShortestMatch sequence")
{
  using Status = polyglot::Field<1, polyglot::Enum<int, size::ShortestMatch, polyglot::CaseByte<2, 'A', 'B'>, polyglot::CaseByte<1, 'A'>>>;
  using Frame = polyglot::Frame<polyglot::Checksum<std::uint8_t, 1, 1, 1, U8, checksum8>, Status, polyglot::Stop<'B'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const auto&) { ++calls; }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 3> invalid{131, 'A', 'B'};
  const std::array<std::uint8_t, 3> valid{65, 'A', 'B'};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
  CHECK(calls == 0);
  CHECK(parser.process(valid) == 3);
  CHECK(calls == 1);
}

TEST_CASE("parser Checksum accepts an empty Enum range in a nonempty frame")
{
  using Status = polyglot::Field<1, polyglot::Enum<int, size::ShortestMatch, polyglot::CaseByte<0>>>;
  using Frame = polyglot::Frame<Status, polyglot::Checksum<std::uint8_t, 1, 0, 0, U8, checksum8>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 1> invalid{1};
  const std::array<std::uint8_t, 1> valid{0};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
  CHECK(calls == 0);
  CHECK(parser.process(valid) == 1);
  CHECK(calls == 1);
}

TEST_CASE("parser Checksum precedes its range")
{
  using BeforeBytes = polyglot::Frame<polyglot::Checksum<std::uint8_t, 1, 1, 1, U8, checksum8>, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>>;
  polyglot::Parser before_bytes{BeforeBytes{{}, {}}, [](const auto&) {}};
  REQUIRE(before_bytes.ok());
  const std::array<std::uint8_t, 3> before_valid{0x83, 0x41, 0x42};
  CHECK(before_bytes.process(before_valid) == before_valid.size());
  const std::array<std::uint8_t, 3> before_corrupt{0x82, 0x41, 0x42};
  CHECK(before_bytes.process(before_corrupt) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
}

TEST_CASE("parser Checksum includes the start marker")
{
  using IncludesStart = polyglot::Frame<polyglot::Start<0x02>, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>, polyglot::Checksum<std::uint8_t, 1, 0, 1, U8, checksum8>>;
  polyglot::Parser includes_start{IncludesStart{{}, {}, {}}, [](const auto&) {}};
  REQUIRE(includes_start.ok());
  const std::array<std::uint8_t, 4> includes_start_valid{0x02, 0x41, 0x42, 0x85};
  CHECK(includes_start.process(includes_start_valid) == includes_start_valid.size());
}

TEST_CASE("parser Checksum includes local prefixes and terminators")
{
  // Physical bytes include the Dynamic size prefix and Terminated terminator.
  using PhysicalBytes = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Dynamic<1, U8>>>, polyglot::Field<2, polyglot::Bytes<size::Terminated<','>>>, polyglot::Checksum<std::uint8_t, 1, 0, 1, U8, checksum8>>;
  polyglot::Parser physical{PhysicalBytes{{}, {}, {}}, [](const auto&) {}};
  REQUIRE(physical.ok());
  const std::array<std::uint8_t, 6> physical_valid{2, 0x41, 0x42, 0x43, ',', 0xF4};
  CHECK(physical.process(physical_valid) == physical_valid.size());
  const std::array<std::uint8_t, 6> values_only_checksum{2, 0x41, 0x42, 0x43, ',', 0xC6};
  CHECK(physical.process(values_only_checksum) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
}
