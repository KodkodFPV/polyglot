#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <cstddef>
#include <initializer_list>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

template<typename Policy>
void check_exact_enum(std::span<const std::uint8_t> valid, std::span<const std::uint8_t> invalid)
{
  using Status = polyglot::Field<7, polyglot::Enum<int, Policy, polyglot::CaseByte<1, 'A'>, polyglot::CaseByte<2, 'A', 0>>>;
  using Frame = polyglot::Frame<Status, polyglot::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.template get<7>().value() == 2);
    REQUIRE(data.template get<7>().has_value());
  }};
  for (std::size_t count = 0; count < valid.size(); ++count)
  {
    CAPTURE(count);
    CHECK(parser.process(valid.first(count)) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(calls == 0);
  }
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 1);
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidEnum));
  CHECK(calls == 1);
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 2);
}

TEST_CASE("parser fixed Enum matches the sequence and requires zero padding")
{
  using Status = polyglot::Field<7, polyglot::Enum<int, size::Fixed<4>, polyglot::CaseByte<1, 'A'>, polyglot::CaseByte<2, 'O', 'K'>>>;
  using Frame = polyglot::Frame<Status>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<7>().value() == 2);
  }};
  const std::array<std::uint8_t, 5> valid{'O', 'K', 0, 0, 0xFF};
  for (std::size_t count = 0; count < 4; ++count)
  {
    CHECK(parser.process(std::span{valid}.first(count)) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(calls == 0);
  }
  CHECK(parser.process(valid) == 4);
  CHECK(calls == 1);
  for (const auto& invalid : {std::array<std::uint8_t, 4>{'O', 'K', ' ', ' '}, std::array<std::uint8_t, 4>{'O', 'K', 0, 1}, std::array<std::uint8_t, 4>{'X', 0, 0, 0}})
  {
    CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidEnum));
    CHECK(calls == 1);
  }
  CHECK(parser.process(valid) == 4);
  CHECK(calls == 2);
}

TEST_CASE("parser dynamic Enum excludes its prefix and preserves trailing zeros")
{
  const std::array<std::uint8_t, 4> valid{2, 'A', 0, '!'};
  const std::array<std::uint8_t, 5> invalid{3, 'A', 0, 0, '!'};
  check_exact_enum<size::Dynamic<1, U8>>(valid, invalid);
}

TEST_CASE("parser terminated Enum excludes its terminator and preserves trailing zeros")
{
  const std::array<std::uint8_t, 5> valid{'A', 0, '\r', '\n', '!'};
  const std::array<std::uint8_t, 6> invalid{'A', 0, 0, '\r', '\n', '!'};
  check_exact_enum<size::Terminated<'\r', '\n'>>(valid, invalid);
}

TEST_CASE("parser ToRegionEnd Enum uses the marker boundary and preserves trailing zeros")
{
  const std::array<std::uint8_t, 3> valid{'A', 0, '!'};
  const std::array<std::uint8_t, 4> invalid{'A', 0, 0, '!'};
  check_exact_enum<size::ToRegionEnd>(valid, invalid);
}

template<typename Policy>
void check_empty_enum(std::span<const std::uint8_t> input)
{
  using Status = polyglot::Field<7, polyglot::Enum<int, Policy, polyglot::CaseByte<0>>>;
  using Frame = polyglot::Frame<Status, polyglot::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.template get<7>().value() == 0);
  }};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser bounded Enum accepts empty cases inside nonempty frames")
{
  const std::array<std::uint8_t, 1> marker{'!'};
  const std::array<std::uint8_t, 2> dynamic{0, '!'};
  const std::array<std::uint8_t, 2> terminated{';', '!'};
  const std::array<std::uint8_t, 3> padded{0, 0, '!'};
  check_empty_enum<size::Fixed<2>>(padded);
  check_empty_enum<size::Dynamic<1, U8>>(dynamic);
  check_empty_enum<size::Terminated<';'>>(terminated);
  check_empty_enum<size::ToRegionEnd>(marker);
}
