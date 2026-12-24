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

using i8 = polyglot::codec::bin::integer_le<std::int8_t>;
using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

template<typename Codec>
concept length_codec = requires { typename polyglot::length<1, 1, 1, Codec>; };

TEST_CASE("parser length subtracts other covered fields from to_region_end")
{
  using length_with_gap = polyglot::frame<polyglot::length<1, 3, 1, u8>, polyglot::field<7, polyglot::value<std::uint8_t, size::fixed<1>, u8>>, polyglot::field<8, polyglot::bytes<size::to_region_end>>, polyglot::stop<0x03>>;
  polyglot::parser gap{length_with_gap{{}, {}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 5> gap_valid{4, 0x55, 0x41, 0x42, 0x03};
  CHECK(gap.process(gap_valid) == gap_valid.size());
  const std::array<std::uint8_t, 3> gap_too_short{1, 0x55, 0x03};
  CHECK(gap.process(gap_too_short) == std::unexpected(polyglot::err::id::field_invalid_length));
  const std::array<std::uint8_t, 4> gap_incomplete{4, 0x55, 0x41, 0x42};
  CHECK(gap.process(gap_incomplete) == std::unexpected(polyglot::err::id::frame_not_ready));
}

TEST_CASE("parser length permits an empty to_region_end payload")
{
  using zero_length_type = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, polyglot::bytes<size::to_region_end>>>;
  polyglot::parser zero_length{zero_length_type{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 1> zero_payload{0};
  CHECK(zero_length.process(zero_payload) == zero_payload.size());
}

TEST_CASE("length rejects signed size codecs")
{
  STATIC_REQUIRE_FALSE(length_codec<i8>);
}

TEST_CASE("parser length validates ranges excluding payload fields")
{
  using length_outside_data = polyglot::frame<polyglot::length<0, 0, 1, u8>, polyglot::field<1, polyglot::bytes<size::fixed<2>>>>;
  polyglot::parser outside_data{length_outside_data{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 3> correct_outside_length{1, 0x41, 0x42};
  CHECK(outside_data.process(correct_outside_length) == correct_outside_length.size());
  const std::array<std::uint8_t, 3> wrong_outside_length{2, 0x41, 0x42};
  CHECK(outside_data.process(wrong_outside_length) == std::unexpected(polyglot::err::id::field_invalid_length));
}

TEST_CASE("parser length resolves to_region_end before a fixed value suffix")
{
  using length_boundary_type = polyglot::frame<polyglot::length<1, 2, 1, u8>, polyglot::field<1, polyglot::bytes<size::to_region_end>>, polyglot::field<2, polyglot::value<std::uint8_t, size::fixed<1>, u8>>>;
  polyglot::parser length_boundary{length_boundary_type{{}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 4> with_fixed_suffix{3, 0x41, 0x42, 0x55};
  CHECK(length_boundary.process(with_fixed_suffix) == with_fixed_suffix.size());
  CHECK(length_boundary.process(std::span{with_fixed_suffix}.first(3)) == std::unexpected(polyglot::err::id::frame_not_ready));
}

TEST_CASE("parser length counts an interior range including checksum")
{
  // Value, bytes, and checksum occupy four physical bytes in range 1..3.
  using interior_range = polyglot::frame<polyglot::length<1, 3, 1, u8>, polyglot::field<7, polyglot::value<std::uint8_t, size::fixed<1>, u8>>, polyglot::field<8, polyglot::bytes<size::fixed<2>>>, polyglot::checksum<std::uint8_t, 1, 2, 2, u8, checksum8>>;
  polyglot::parser interior{interior_range{{}, {}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 5> interior_valid{4, 0x55, 0x41, 0x42, 0x83};
  CHECK(interior.process(interior_valid) == interior_valid.size());
  for (std::uint8_t declared : {std::uint8_t{0}, std::uint8_t{2}, std::uint8_t{3}, std::uint8_t{5}, std::uint8_t{255}})
  {
    const std::array<std::uint8_t, 5> frame{declared, 0x55, 0x41, 0x42, 0x83};
    CAPTURE(declared);
    CHECK(interior.process(frame) == std::unexpected(polyglot::err::id::field_invalid_length));
  }
}

TEST_CASE("parser length counts a complete frame including markers")
{
  // The full range includes both markers and the length field itself.
  using whole_frame_range = polyglot::frame<polyglot::start<0x02>, polyglot::length<0, 4, 1, u8>, polyglot::field<1, polyglot::bytes<size::fixed<1>>>, polyglot::checksum<std::uint8_t, 1, 2, 2, u8, checksum8>, polyglot::stop<0x03>>;
  polyglot::parser whole{whole_frame_range{{}, {}, {}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 5> whole_valid{0x02, 5, 0x41, 0x41, 0x03};
  CHECK(whole.process(whole_valid) == whole_valid.size());
  for (std::uint8_t declared : {std::uint8_t{0}, std::uint8_t{1}, std::uint8_t{4}})
  {
    const std::array<std::uint8_t, 5> frame{0x02, declared, 0x41, 0x41, 0x03};
    CAPTURE(declared);
    CHECK(whole.process(frame) == std::unexpected(polyglot::err::id::field_invalid_length));
  }
}

TEST_CASE("parser length counts local prefixes and terminators")
{
  // The dynamic prefix and terminated terminator count toward range 1..2.
  using variable_fields = polyglot::frame<polyglot::length<1, 2, 1, u8>, polyglot::field<1, polyglot::bytes<size::dynamic<1, u8>>>, polyglot::field<2, polyglot::bytes<size::terminated<','>>>>;
  polyglot::parser variable{variable_fields{{}, {}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 6> variable_valid{5, 2, 0x41, 0x42, 0x43, ','};
  CHECK(variable.process(variable_valid) == variable_valid.size());
  const std::array<std::uint8_t, 6> value_bytes_only{3, 2, 0x41, 0x42, 0x43, ','};
  CHECK(variable.process(value_bytes_only) == std::unexpected(polyglot::err::id::field_invalid_length));
}

TEST_CASE("parser length bounds every covered size policy before its bytes arrive")
{
  using dynamic_type = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, polyglot::bytes<size::dynamic<1, u8>>>>;
  polyglot::parser dynamic{dynamic_type{{}, {}}, [](const auto&) {}};
  const std::array<std::uint8_t, 2> long_prefix{2, 5};
  CHECK(dynamic.process(long_prefix) == std::unexpected(polyglot::err::id::field_invalid_length));

  using terminated_type = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, polyglot::bytes<size::terminated<0>>>>;
  polyglot::parser terminated{terminated_type{{}, {}}, [](const auto&) {}};
  // The only permitted byte is not the terminator, and later input cannot extend the field.
  const std::array<std::uint8_t, 3> unterminated{1, 0x41, 0};
  CHECK(terminated.process(std::span{unterminated}.first(2)) == std::unexpected(polyglot::err::id::field_invalid_terminator));
  CHECK(terminated.process(unterminated) == std::unexpected(polyglot::err::id::field_invalid_terminator));
}

TEST_CASE("parser length places a stop that also occurs inside the bounded list")
{
  using items = polyglot::list<polyglot::bytes<size::terminated<0>>, 0, 4, size::to_region_end, polyglot::split::implicit>;
  using frame_type = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, items>, polyglot::stop<0>>;

  std::size_t calls = 0;
  polyglot::parser parser{frame_type{{}, {}, {}}, [&](const polyglot::frame_data<frame_type>& data)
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

TEST_CASE("parser length reports a short range as soon as it ends")
{
  using frame_type = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, polyglot::bytes<size::fixed<2>>>, polyglot::stop<'!'>>;
  polyglot::parser parser{frame_type{{}, {}, {}}, [](const auto&) {}};

  // Three declared bytes cannot match a two-byte range, whatever follows it.
  const std::array<std::uint8_t, 4> input{3, 'A', 'B', 'C'};
  CHECK(parser.process(std::span{input}.first(3)) == std::unexpected(polyglot::err::id::field_invalid_length));
  CHECK(parser.process(input) == std::unexpected(polyglot::err::id::field_invalid_length));
}

TEST_CASE("parser length rejects a range whose end is not a possible offset")
{
  using codec = polyglot::codec::bin::integer_le<std::size_t>;
  using frame_type = polyglot::frame<polyglot::length<1, 1, sizeof(std::size_t), codec>, polyglot::field<1, polyglot::bytes<size::to_region_end>>>;
  polyglot::parser parser{frame_type{{}, {}}, [](const auto&) {}};

  std::array<std::uint8_t, sizeof(std::size_t)> input{};
  input.fill(0xFF);
  CHECK(parser.process(input) == std::unexpected(polyglot::err::id::field_invalid_length));

  // The range starts after the length itself, so the largest usable value is smaller by its width.
  input[0] = 0xFF - sizeof(std::size_t);
  CHECK(parser.process(input) == std::unexpected(polyglot::err::id::frame_not_ready));
  ++input[0];
  CHECK(parser.process(input) == std::unexpected(polyglot::err::id::field_invalid_length));
}

TEST_CASE("parser length rejects a missing terminator once its range has arrived")
{
  using frame_type = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, polyglot::bytes<size::terminated<'\r', '\n'>>>>;
  polyglot::parser parser{frame_type{{}, {}}, [](const auto&) {}};

  const std::array<std::uint8_t, 4> missing{3, 'A', 'B', 'C'};
  const std::array<std::uint8_t, 4> present{3, 'A', '\r', '\n'};
  for (std::size_t count = 0; count < present.size(); ++count)
  {
    CAPTURE(count);
    CHECK(parser.process(std::span{missing}.first(count)) == std::unexpected(polyglot::err::id::frame_not_ready));
    CHECK(parser.process(std::span{present}.first(count)) == std::unexpected(polyglot::err::id::frame_not_ready));
  }
  CHECK(parser.process(missing) == std::unexpected(polyglot::err::id::field_invalid_terminator));
  CHECK(parser.process(present) == present.size());
}
