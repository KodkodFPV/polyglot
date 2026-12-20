#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>

#include <cstdint>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;

TEST_CASE("parser marked frame reports marker errors")
{
  using Marked = polyglot::Frame<polyglot::Start<0xAA, 0x55>, polyglot::Field<1, polyglot::Bytes<size::Fixed<1>>>, polyglot::Stop<0x03>, polyglot::Delimiter<0x0D, 0x0A>>;
  polyglot::Parser marked{Marked{{}, {}, {}, {}}, [](const auto&) {}};
  REQUIRE(marked.ok());

  const std::array<std::uint8_t, 6> valid{0xAA, 0x55, 0x41, 0x03, 0x0D, 0x0A};
  CHECK(marked.process(valid) == valid.size());
  const std::array<std::uint8_t, 6> bad_start{0xAA, 0x54, 0x41, 0x03, 0x0D, 0x0A};
  CHECK(marked.process(bad_start) == std::unexpected(polyglot::err::ID::FieldInvalidStart));
  const std::array<std::uint8_t, 6> bad_stop{0xAA, 0x55, 0x41, 0x04, 0x0D, 0x0A};
  CHECK(marked.process(bad_stop) == std::unexpected(polyglot::err::ID::FieldInvalidStop));
  const std::array<std::uint8_t, 6> bad_delimiter{0xAA, 0x55, 0x41, 0x03, 0x0D, 0x0B};
  CHECK(marked.process(bad_delimiter) == std::unexpected(polyglot::err::ID::FieldInvalidDelimetr));
  CHECK(marked.process(std::span{valid}.first(1)) == std::unexpected(polyglot::err::ID::FrameNotReady));
}

TEST_CASE("parser Start alone forms a frame")
{
  using StartOnly = polyglot::Frame<polyglot::Start<0x7E>>;
  polyglot::Parser start_only{StartOnly{{}}, [](const auto&) {}};
  REQUIRE(start_only.ok());
  const std::array<std::uint8_t, 1> valid_start{0x7E};
  const std::array<std::uint8_t, 1> invalid_start{0x7F};
  CHECK(start_only.process(valid_start) == valid_start.size());
  CHECK(start_only.process(invalid_start) == std::unexpected(polyglot::err::ID::FieldInvalidStart));
}

TEST_CASE("parser Stop alone forms a frame")
{
  using StopOnly = polyglot::Frame<polyglot::Stop<0x03>>;
  polyglot::Parser stop_only{StopOnly{{}}, [](const auto&) {}};
  REQUIRE(stop_only.ok());
  const std::array<std::uint8_t, 1> valid_stop{0x03};
  const std::array<std::uint8_t, 1> invalid_stop{0x04};
  CHECK(stop_only.process(valid_stop) == valid_stop.size());
  CHECK(stop_only.process(invalid_stop) == std::unexpected(polyglot::err::ID::FieldInvalidStop));
}

TEST_CASE("parser Delimiter alone forms a frame")
{
  using DelimiterOnly = polyglot::Frame<polyglot::Delimiter<0x0A>>;
  polyglot::Parser delimiter_only{DelimiterOnly{{}}, [](const auto&) {}};
  REQUIRE(delimiter_only.ok());
  const std::array<std::uint8_t, 1> valid_delimiter{0x0A};
  const std::array<std::uint8_t, 1> invalid_delimiter{0x0B};
  CHECK(delimiter_only.process(valid_delimiter) == valid_delimiter.size());
  CHECK(delimiter_only.process(invalid_delimiter) == std::unexpected(polyglot::err::ID::FieldInvalidDelimetr));
}
