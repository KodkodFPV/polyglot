#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>
#include <expected>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

TEST_CASE("parser Checksum follows its range")
{
  using AfterBytes = polyglot::schema::Frame<field::Bytes<1, size::Fixed<2>>, field::Checksum<0, 0, 1, std::uint8_t, U8, checksum8>>;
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
  using Fixed = field::Enum<int, 1, size::Fixed<3>, field::Case<1, 'A'>>;
  using Dynamic = field::Enum<int, 2, size::Dynamic<1, U8>, field::Case<2, 'A', 'B'>>;
  using Terminated = field::Enum<int, 3, size::Terminated<';'>, field::Case<3, 'C'>>;
  using Matching = field::Enum<int, 4, size::LongestMatch, field::Case<4, 'D'>, field::Case<5, 'D', 'E'>>;
  using Frame = polyglot::schema::Frame<field::Start<'$'>, field::Bytes<9, size::Dynamic<1, U8>>, field::Checksum<3, 6, 1, std::uint8_t, U8, checksum8>, Fixed, Dynamic, Terminated, Matching, field::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}, {}, {}, {}}, [&](const polyglot::schema::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get_enum<4>() == (calls == 1 ? 4 : 5));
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
  using Status = field::Enum<int, 1, size::ShortestMatch, field::Case<2, 'A', 'B'>, field::Case<1, 'A'>>;
  using Frame = polyglot::schema::Frame<field::Checksum<1, 1, 1, std::uint8_t, U8, checksum8>, Status, field::Stop<'B'>>;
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
  using Status = field::Enum<int, 1, size::ShortestMatch, field::Case<0>>;
  using Frame = polyglot::schema::Frame<Status, field::Checksum<0, 0, 1, std::uint8_t, U8, checksum8>>;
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
  using BeforeBytes = polyglot::schema::Frame<field::Checksum<1, 1, 1, std::uint8_t, U8, checksum8>, field::Bytes<1, size::Fixed<2>>>;
  polyglot::Parser before_bytes{BeforeBytes{{}, {}}, [](const auto&) {}};
  REQUIRE(before_bytes.ok());
  const std::array<std::uint8_t, 3> before_valid{0x83, 0x41, 0x42};
  CHECK(before_bytes.process(before_valid) == before_valid.size());
  const std::array<std::uint8_t, 3> before_corrupt{0x82, 0x41, 0x42};
  CHECK(before_bytes.process(before_corrupt) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
}

TEST_CASE("parser Checksum includes the start marker")
{
  using IncludesStart = polyglot::schema::Frame<field::Start<0x02>, field::Bytes<1, size::Fixed<2>>, field::Checksum<0, 1, 1, std::uint8_t, U8, checksum8>>;
  polyglot::Parser includes_start{IncludesStart{{}, {}, {}}, [](const auto&) {}};
  REQUIRE(includes_start.ok());
  const std::array<std::uint8_t, 4> includes_start_valid{0x02, 0x41, 0x42, 0x85};
  CHECK(includes_start.process(includes_start_valid) == includes_start_valid.size());
}

TEST_CASE("parser Checksum includes local prefixes and terminators")
{
  // Physical bytes include the Dynamic size prefix and Terminated terminator.
  using PhysicalBytes = polyglot::schema::Frame<field::Bytes<1, size::Dynamic<1, U8>>, field::Bytes<2, size::Terminated<','>>, field::Checksum<0, 1, 1, std::uint8_t, U8, checksum8>>;
  polyglot::Parser physical{PhysicalBytes{{}, {}, {}}, [](const auto&) {}};
  REQUIRE(physical.ok());
  const std::array<std::uint8_t, 6> physical_valid{2, 0x41, 0x42, 0x43, ',', 0xF4};
  CHECK(physical.process(physical_valid) == physical_valid.size());
  const std::array<std::uint8_t, 6> values_only_checksum{2, 0x41, 0x42, 0x43, ',', 0xC6};
  CHECK(physical.process(values_only_checksum) == std::unexpected(polyglot::err::ID::ChecksumInvalid));
}
