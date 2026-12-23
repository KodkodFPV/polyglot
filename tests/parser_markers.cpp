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

  const std::array<std::uint8_t, 6> valid{0xAA, 0x55, 0x41, 0x03, 0x0D, 0x0A};
  CHECK(marked.process(valid) == valid.size());
  const std::array<std::uint8_t, 6> bad_start{0xAA, 0x54, 0x41, 0x03, 0x0D, 0x0A};
  CHECK(marked.process(bad_start) == std::unexpected(polyglot::err::ID::FieldInvalidStart));
  const std::array<std::uint8_t, 6> bad_stop{0xAA, 0x55, 0x41, 0x04, 0x0D, 0x0A};
  CHECK(marked.process(bad_stop) == std::unexpected(polyglot::err::ID::FieldInvalidStop));
  const std::array<std::uint8_t, 6> bad_delimiter{0xAA, 0x55, 0x41, 0x03, 0x0D, 0x0B};
  CHECK(marked.process(bad_delimiter) == std::unexpected(polyglot::err::ID::FieldInvalidDelimiter));
  CHECK(marked.process(std::span{valid}.first(1)) == std::unexpected(polyglot::err::ID::FrameNotReady));
}
