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
  using marked_type = polyglot::frame<polyglot::start<0xAA, 0x55>, polyglot::field<1, polyglot::bytes<size::fixed<1>>>, polyglot::stop<0x03>, polyglot::delimiter<0x0D, 0x0A>>;
  polyglot::parser marked{marked_type{{}, {}, {}, {}}, [](const auto&) {}};

  const std::array<std::uint8_t, 6> valid{0xAA, 0x55, 0x41, 0x03, 0x0D, 0x0A};
  CHECK(marked.process(valid) == valid.size());
  const std::array<std::uint8_t, 6> bad_start{0xAA, 0x54, 0x41, 0x03, 0x0D, 0x0A};
  CHECK(marked.process(bad_start) == std::unexpected(polyglot::err::id::field_invalid_start));
  const std::array<std::uint8_t, 6> bad_stop{0xAA, 0x55, 0x41, 0x04, 0x0D, 0x0A};
  CHECK(marked.process(bad_stop) == std::unexpected(polyglot::err::id::field_invalid_stop));
  const std::array<std::uint8_t, 6> bad_delimiter{0xAA, 0x55, 0x41, 0x03, 0x0D, 0x0B};
  CHECK(marked.process(bad_delimiter) == std::unexpected(polyglot::err::id::field_invalid_delimiter));
  CHECK(marked.process(std::span{valid}.first(1)) == std::unexpected(polyglot::err::id::frame_not_ready));
}
