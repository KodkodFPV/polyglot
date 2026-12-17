#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <initializer_list>
#include <array>
#include <span>
#include <expected>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;

using I8 = polyglot::codec::bin::IntegerLE<std::int8_t>;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

TEST_CASE("parser Length counts Enum padding prefixes terminators and selected match widths")
{
  using Fixed = field::Enum<int, 1, size::Fixed<3>, field::Case<1, 'A'>>;
  using Dynamic = field::Enum<int, 2, size::Dynamic<1, U8>, field::Case<2, 'A', 'B'>>;
  using Terminated = field::Enum<int, 3, size::Terminated<';'>, field::Case<3, 'C'>>;
  using Matching = field::Enum<int, 4, size::LongestMatch, field::Case<4, 'D'>, field::Case<5, 'D', 'E'>>;
  using Frame = polyglot::schema::Frame<field::Length<1, 4, 1, U8>, Fixed, Dynamic, Terminated, Matching, field::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}, {}}, [&](const polyglot::schema::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get_enum<1>() == 1);
    CHECK(data.get_enum<2>() == 2);
    CHECK(data.get_enum<3>() == 3);
    CHECK(data.get_enum<4>() == (calls == 1 ? 4 : 5));
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 11> first{9, 'A', 0, 0, 2, 'A', 'B', 'C', ';', 'D', '!'};
  auto wrong = first;
  wrong[0] = 5; // Counts only case sequences, omitting padding, prefix and terminator.
  CHECK(parser.process(wrong) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  CHECK(calls == 0);
  CHECK(parser.process(first) == first.size());
  const std::array<std::uint8_t, 12> second{10, 'A', 0, 0, 2, 'A', 'B', 'C', ';', 'D', 'E', '!'};
  CHECK(parser.process(second) == second.size());
  CHECK(calls == 2);
}

TEST_CASE("parser Length counts only the selected ShortestMatch sequence")
{
  using Status = field::Enum<int, 1, size::ShortestMatch, field::Case<2, 'A', 'B'>, field::Case<1, 'A'>>;
  using Frame = polyglot::schema::Frame<field::Length<1, 1, 1, U8>, Status, field::Stop<'B'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const auto&) { ++calls; }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 3> invalid{2, 'A', 'B'};
  const std::array<std::uint8_t, 3> valid{1, 'A', 'B'};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  CHECK(calls == 0);
  CHECK(parser.process(valid) == 3);
  CHECK(calls == 1);
}

TEST_CASE("parser Length accepts an empty matching field in a nonempty frame")
{
  using Status = field::Enum<int, 1, size::ShortestMatch, field::Case<0>>;
  using Frame = polyglot::schema::Frame<field::Length<1, 1, 1, U8>, Status>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 1> invalid{1};
  const std::array<std::uint8_t, 1> valid{0};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  CHECK(calls == 0);
  CHECK(parser.process(valid) == 1);
  CHECK(calls == 1);
}

TEST_CASE("parser Length subtracts other covered fields from Remaining")
{
  using LengthWithGap = polyglot::schema::Frame<field::Length<1, 3, 1, U8>, field::Value<std::uint8_t, 7, size::Fixed<1>, U8>, field::Bytes<8, size::Remaining>, field::Stop<0x03>>;
  polyglot::Parser gap{LengthWithGap{{}, {}, {}, {}}, [](const auto&) {}};
  REQUIRE(gap.ok());
  const std::array<std::uint8_t, 5> gap_valid{4, 0x55, 0x41, 0x42, 0x03};
  CHECK(gap.process(gap_valid) == gap_valid.size());
  const std::array<std::uint8_t, 3> gap_too_short{1, 0x55, 0x03};
  CHECK(gap.process(gap_too_short) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  const std::array<std::uint8_t, 4> gap_incomplete{4, 0x55, 0x41, 0x42};
  CHECK(gap.process(gap_incomplete) == std::unexpected(polyglot::err::ID::FrameNotReady));
}

TEST_CASE("parser Length may include its own wire width")
{
  using SelfInclusive = polyglot::schema::Frame<field::Length<0, 1, 1, U8>, field::Bytes<1, size::Remaining>>;
  polyglot::Parser self_inclusive{SelfInclusive{{}, {}}, [](const auto&) {}};
  REQUIRE(self_inclusive.ok());
  const std::array<std::uint8_t, 3> self_valid{3, 0x41, 0x42};
  CHECK(self_inclusive.process(self_valid) == self_valid.size());
}

TEST_CASE("parser Length permits an empty Remaining payload")
{
  using ZeroLength = polyglot::schema::Frame<field::Length<1, 1, 1, U8>, field::Bytes<1, size::Remaining>>;
  polyglot::Parser zero_length{ZeroLength{{}, {}}, [](const auto&) {}};
  REQUIRE(zero_length.ok());
  const std::array<std::uint8_t, 1> zero_payload{0};
  CHECK(zero_length.process(zero_payload) == zero_payload.size());
}

TEST_CASE("parser Length rejects negative counts")
{
  using SignedLength = polyglot::schema::Frame<field::Length<1, 1, 1, I8>, field::Bytes<1, size::Remaining>>;
  polyglot::Parser signed_length{SignedLength{{}, {}}, [](const auto&) {}};
  REQUIRE(signed_length.ok());
  const std::array<std::uint8_t, 1> negative_length{0xFF};
  CHECK(signed_length.process(negative_length) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
}

TEST_CASE("parser Length validates fixed payload widths")
{
  using FixedWithLength = polyglot::schema::Frame<field::Length<1, 1, 1, U8>, field::Bytes<1, size::Fixed<2>>>;
  polyglot::Parser fixed_with_length{FixedWithLength{{}, {}}, [](const auto&) {}};
  REQUIRE(fixed_with_length.ok());
  const std::array<std::uint8_t, 3> correct_fixed_length{2, 0x41, 0x42};
  CHECK(fixed_with_length.process(correct_fixed_length) == correct_fixed_length.size());
  const std::array<std::uint8_t, 3> wrong_fixed_length{1, 0x41, 0x42};
  CHECK(fixed_with_length.process(wrong_fixed_length) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
}

TEST_CASE("parser Length validates ranges excluding payload fields")
{
  using LengthOutsideData = polyglot::schema::Frame<field::Length<0, 0, 1, U8>, field::Bytes<1, size::Fixed<2>>>;
  polyglot::Parser outside_data{LengthOutsideData{{}, {}}, [](const auto&) {}};
  REQUIRE(outside_data.ok());
  const std::array<std::uint8_t, 3> correct_outside_length{1, 0x41, 0x42};
  CHECK(outside_data.process(correct_outside_length) == correct_outside_length.size());
  const std::array<std::uint8_t, 3> wrong_outside_length{2, 0x41, 0x42};
  CHECK(outside_data.process(wrong_outside_length) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
}

TEST_CASE("parser Length counts zero-width fixed fields as zero")
{
  using EmptyFixed = polyglot::schema::Frame<field::Length<1, 1, 1, U8>, field::Bytes<1, size::Fixed<0>>>;
  polyglot::Parser empty_fixed{EmptyFixed{{}, {}}, [](const auto&) {}};
  REQUIRE(empty_fixed.ok());
  const std::array<std::uint8_t, 1> correct_empty_length{0};
  CHECK(empty_fixed.process(correct_empty_length) == correct_empty_length.size());
  const std::array<std::uint8_t, 1> wrong_empty_length{1};
  CHECK(empty_fixed.process(wrong_empty_length) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
}

TEST_CASE("parser Length resolves Remaining before a fixed value suffix")
{
  using LengthBoundary = polyglot::schema::Frame<field::Length<1, 2, 1, U8>, field::Bytes<1, size::Remaining>, field::Value<std::uint8_t, 2, size::Fixed<1>, U8>>;
  polyglot::Parser length_boundary{LengthBoundary{{}, {}, {}}, [](const auto&) {}};
  REQUIRE(length_boundary.ok());
  const std::array<std::uint8_t, 4> with_fixed_suffix{3, 0x41, 0x42, 0x55};
  CHECK(length_boundary.process(with_fixed_suffix) == with_fixed_suffix.size());
  CHECK(length_boundary.process(std::span{with_fixed_suffix}.first(3)) == std::unexpected(polyglot::err::ID::FrameNotReady));
}

TEST_CASE("parser Length counts an interior range including Checksum")
{
  // Value, Bytes, and Checksum occupy four physical bytes in range 1..3.
  using InteriorRange = polyglot::schema::Frame<field::Length<1, 3, 1, U8>, field::Value<std::uint8_t, 7, size::Fixed<1>, U8>, field::Bytes<8, size::Fixed<2>>, field::Checksum<2, 2, 1, std::uint8_t, U8, checksum8>>;
  polyglot::Parser interior{InteriorRange{{}, {}, {}, {}}, [](const auto&) {}};
  REQUIRE(interior.ok());
  const std::array<std::uint8_t, 5> interior_valid{4, 0x55, 0x41, 0x42, 0x83};
  CHECK(interior.process(interior_valid) == interior_valid.size());
  for (std::uint8_t declared : {std::uint8_t{0}, std::uint8_t{2}, std::uint8_t{3}, std::uint8_t{5}, std::uint8_t{255}})
  {
    const std::array<std::uint8_t, 5> frame{declared, 0x55, 0x41, 0x42, 0x83};
    CAPTURE(declared);
    CHECK(interior.process(frame) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  }
}

TEST_CASE("parser Length counts a complete frame including markers")
{
  // The full range includes both markers and the Length field itself.
  using WholeFrameRange = polyglot::schema::Frame<field::Start<0x02>, field::Length<0, 4, 1, U8>, field::Bytes<1, size::Fixed<1>>, field::Checksum<2, 2, 1, std::uint8_t, U8, checksum8>, field::Stop<0x03>>;
  polyglot::Parser whole{WholeFrameRange{{}, {}, {}, {}, {}}, [](const auto&) {}};
  REQUIRE(whole.ok());
  const std::array<std::uint8_t, 5> whole_valid{0x02, 5, 0x41, 0x41, 0x03};
  CHECK(whole.process(whole_valid) == whole_valid.size());
  for (std::uint8_t declared : {std::uint8_t{0}, std::uint8_t{1}, std::uint8_t{4}})
  {
    const std::array<std::uint8_t, 5> frame{0x02, declared, 0x41, 0x41, 0x03};
    CAPTURE(declared);
    CHECK(whole.process(frame) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  }
}

TEST_CASE("parser Length counts local prefixes and terminators")
{
  // The Dynamic prefix and Terminated terminator count toward range 1..2.
  using VariableFields = polyglot::schema::Frame<field::Length<1, 2, 1, U8>, field::Bytes<1, size::Dynamic<1, U8>>, field::Bytes<2, size::Terminated<','>>>;
  polyglot::Parser variable{VariableFields{{}, {}, {}}, [](const auto&) {}};
  REQUIRE(variable.ok());
  const std::array<std::uint8_t, 6> variable_valid{5, 2, 0x41, 0x42, 0x43, ','};
  CHECK(variable.process(variable_valid) == variable_valid.size());
  const std::array<std::uint8_t, 6> value_bytes_only{3, 2, 0x41, 0x42, 0x43, ','};
  CHECK(variable.process(value_bytes_only) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
}
