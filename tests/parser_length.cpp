#include <polyglot/schema/fields/containers.hpp>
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

namespace size = polyglot::size;

using I8 = polyglot::codec::bin::IntegerLE<std::int8_t>;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

template<typename Codec>
concept LengthCodec = requires { typename polyglot::Length<1, 1, 1, Codec>; };

TEST_CASE("parser Length counts Enum padding prefixes and terminators")
{
  using Fixed = polyglot::Field<1, polyglot::Enum<int, size::Fixed<3>, polyglot::CaseByte<1, 'A'>>>;
  using Dynamic = polyglot::Field<2, polyglot::Enum<int, size::Dynamic<1, U8>, polyglot::CaseByte<2, 'A', 'B'>>>;
  using Terminated = polyglot::Field<3, polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<3, 'C'>>>;
  using Frame = polyglot::Frame<polyglot::Length<1, 3, 1, U8>, Fixed, Dynamic, Terminated, polyglot::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<1>().value() == 1);
    CHECK(data.get<2>().value() == 2);
    CHECK(data.get<3>().value() == 3);
  }};
  const std::array<std::uint8_t, 10> frame{8, 'A', 0, 0, 2, 'A', 'B', 'C', ';', '!'};
  auto wrong = frame;
  wrong[0] = 5; // Counting only the case sequences omits padding, the prefix and the terminator.
  CHECK(parser.process(wrong) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  CHECK(calls == 0);
  CHECK(parser.process(frame) == frame.size());
  CHECK(calls == 1);
}

TEST_CASE("parser Length accepts an empty Enum case in a nonempty frame")
{
  using Status = polyglot::Field<1, polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<0>>>;
  using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, Status>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) { ++calls; CHECK(data.get<1>().value() == 0); }};
  const std::array<std::uint8_t, 2> invalid{0, ';'};
  const std::array<std::uint8_t, 2> valid{1, ';'};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  CHECK(calls == 0);
  CHECK(parser.process(valid) == valid.size());
  CHECK(calls == 1);
}

TEST_CASE("parser Length subtracts other covered fields from ToRegionEnd")
{
  using LengthWithGap = polyglot::Frame<polyglot::Length<1, 3, 1, U8>, polyglot::Field<7, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, polyglot::Field<8, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Stop<0x03>>;
  polyglot::Parser gap{LengthWithGap{{}, {}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 5> gap_valid{4, 0x55, 0x41, 0x42, 0x03};
  CHECK(gap.process(gap_valid) == gap_valid.size());
  const std::array<std::uint8_t, 3> gap_too_short{1, 0x55, 0x03};
  CHECK(gap.process(gap_too_short) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  const std::array<std::uint8_t, 4> gap_incomplete{4, 0x55, 0x41, 0x42};
  CHECK(gap.process(gap_incomplete) == std::unexpected(polyglot::err::ID::FrameNotReady));
}

TEST_CASE("parser Length may include its own wire width")
{
  using SelfInclusive = polyglot::Frame<polyglot::Length<0, 1, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>>;
  polyglot::Parser self_inclusive{SelfInclusive{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 3> self_valid{3, 0x41, 0x42};
  CHECK(self_inclusive.process(self_valid) == self_valid.size());
}

TEST_CASE("parser Length permits an empty ToRegionEnd payload")
{
  using ZeroLength = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>>;
  polyglot::Parser zero_length{ZeroLength{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 1> zero_payload{0};
  CHECK(zero_length.process(zero_payload) == zero_payload.size());
}

TEST_CASE("Length rejects signed size codecs")
{
  STATIC_REQUIRE_FALSE(LengthCodec<I8>);
}

TEST_CASE("parser Length validates fixed payload widths")
{
  using FixedWithLength = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>>;
  polyglot::Parser fixed_with_length{FixedWithLength{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 3> correct_fixed_length{2, 0x41, 0x42};
  CHECK(fixed_with_length.process(correct_fixed_length) == correct_fixed_length.size());
  const std::array<std::uint8_t, 3> wrong_fixed_length{1, 0x41, 0x42};
  CHECK(fixed_with_length.process(wrong_fixed_length) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
}

TEST_CASE("parser Length validates ranges excluding payload fields")
{
  using LengthOutsideData = polyglot::Frame<polyglot::Length<0, 0, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>>;
  polyglot::Parser outside_data{LengthOutsideData{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 3> correct_outside_length{1, 0x41, 0x42};
  CHECK(outside_data.process(correct_outside_length) == correct_outside_length.size());
  const std::array<std::uint8_t, 3> wrong_outside_length{2, 0x41, 0x42};
  CHECK(outside_data.process(wrong_outside_length) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
}

TEST_CASE("parser Length resolves ToRegionEnd before a fixed value suffix")
{
  using LengthBoundary = polyglot::Frame<polyglot::Length<1, 2, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Field<2, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>>;
  polyglot::Parser length_boundary{LengthBoundary{{}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 4> with_fixed_suffix{3, 0x41, 0x42, 0x55};
  CHECK(length_boundary.process(with_fixed_suffix) == with_fixed_suffix.size());
  CHECK(length_boundary.process(std::span{with_fixed_suffix}.first(3)) == std::unexpected(polyglot::err::ID::FrameNotReady));
}

TEST_CASE("parser Length counts an interior range including Checksum")
{
  // Value, Bytes, and Checksum occupy four physical bytes in range 1..3.
  using InteriorRange = polyglot::Frame<polyglot::Length<1, 3, 1, U8>, polyglot::Field<7, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, polyglot::Field<8, polyglot::Bytes<size::Fixed<2>>>, polyglot::Checksum<std::uint8_t, 1, 2, 2, U8, checksum8>>;
  polyglot::Parser interior{InteriorRange{{}, {}, {}, {}}, [](const auto&) {}};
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
  using WholeFrameRange = polyglot::Frame<polyglot::Start<0x02>, polyglot::Length<0, 4, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Fixed<1>>>, polyglot::Checksum<std::uint8_t, 1, 2, 2, U8, checksum8>, polyglot::Stop<0x03>>;
  polyglot::Parser whole{WholeFrameRange{{}, {}, {}, {}, {}}, [](const auto&) {}};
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
  using VariableFields = polyglot::Frame<polyglot::Length<1, 2, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Dynamic<1, U8>>>, polyglot::Field<2, polyglot::Bytes<size::Terminated<','>>>>;
  polyglot::Parser variable{VariableFields{{}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 6> variable_valid{5, 2, 0x41, 0x42, 0x43, ','};
  CHECK(variable.process(variable_valid) == variable_valid.size());
  const std::array<std::uint8_t, 6> value_bytes_only{3, 2, 0x41, 0x42, 0x43, ','};
  CHECK(variable.process(value_bytes_only) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
}

TEST_CASE("parser Length bounds every covered size policy before its bytes arrive")
{
  using Dynamic = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Dynamic<1, U8>>>>;
  polyglot::Parser dynamic{Dynamic{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 2> long_prefix{2, 5};
  CHECK(dynamic.process(long_prefix) == std::unexpected(polyglot::err::ID::FieldInvalidLength));

  using Terminated = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Terminated<0>>>>;
  polyglot::Parser terminated{Terminated{{}, {}}, [](const auto&) {}};
  // The only permitted byte is not the terminator, and later input cannot extend the field.
  const std::array<std::uint8_t, 3> unterminated{1, 0x41, 0};
  CHECK(terminated.process(std::span{unterminated}.first(2)) == std::unexpected(polyglot::err::ID::FieldInvalidTerminator));
  CHECK(terminated.process(unterminated) == std::unexpected(polyglot::err::ID::FieldInvalidTerminator));
}

TEST_CASE("parser Length places a Stop that also occurs inside the bounded list")
{
  using Items = polyglot::List<polyglot::Bytes<size::Terminated<0>>, 0, 4, size::ToRegionEnd, polyglot::split::Implicit>;
  using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, polyglot::Field<1, Items>, polyglot::Stop<0>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    REQUIRE(data.get<1>().size() == 2);
    CHECK(data.get<1>()[0]->front() == 0x41);
    CHECK(data.get<1>()[1]->front() == 0x42);
  }};
  const std::array<std::uint8_t, 6> input{4, 0x41, 0, 0x42, 0, 0};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser Length reports a short range as soon as it ends")
{
  using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>, polyglot::Stop<'!'>>;
  polyglot::Parser parser{Frame{{}, {}, {}}, [](const auto&) {}};

  // Three declared bytes cannot match a two-byte range, whatever follows it.
  const std::array<std::uint8_t, 4> input{3, 'A', 'B', 'C'};
  CHECK(parser.process(std::span{input}.first(3)) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
  CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
}

TEST_CASE("parser Length rejects a range whose end is not a possible offset")
{
  using Codec = polyglot::codec::bin::IntegerLE<std::size_t>;
  using Frame = polyglot::Frame<polyglot::Length<1, 1, sizeof(std::size_t), Codec>, polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>>;
  polyglot::Parser parser{Frame{{}, {}}, [](const auto&) {}};

  std::array<std::uint8_t, sizeof(std::size_t)> input{};
  input.fill(0xFF);
  CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::FieldInvalidLength));

  // The range starts after the Length itself, so the largest usable value is smaller by its width.
  input[0] = 0xFF - sizeof(std::size_t);
  CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::FrameNotReady));
  ++input[0];
  CHECK(parser.process(input) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
}

TEST_CASE("parser Length rejects a missing terminator once its range has arrived")
{
  using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Terminated<'\r', '\n'>>>>;
  polyglot::Parser parser{Frame{{}, {}}, [](const auto&) {}};

  const std::array<std::uint8_t, 4> missing{3, 'A', 'B', 'C'};
  const std::array<std::uint8_t, 4> present{3, 'A', '\r', '\n'};
  for (std::size_t count = 0; count < present.size(); ++count)
  {
    CAPTURE(count);
    CHECK(parser.process(std::span{missing}.first(count)) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(parser.process(std::span{present}.first(count)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  }
  CHECK(parser.process(missing) == std::unexpected(polyglot::err::ID::FieldInvalidTerminator));
  CHECK(parser.process(present) == present.size());
}
