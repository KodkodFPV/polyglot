#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <cstddef>
#include <initializer_list>
#include <array>
#include <string_view>
#include <span>
#include <optional>
#include <expected>
#include <string>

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

template<typename... Cases>
void check_matched(std::string_view input, std::expected<std::size_t, polyglot::err::ID> result, std::optional<int> value = std::nullopt)
{
  using Status = polyglot::Field<7, polyglot::Enum<int, size::Matched, Cases...>>;
  using Frame = polyglot::Frame<Status>;
  std::optional<int> received;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data) { received = data.template get<7>(); }};
  CAPTURE(std::string{input});
  CHECK(parser.process(ascii_bytes(input)) == result);
  CHECK(received == value);
}

TEST_CASE("parser matched Enum ends its field after the case")
{
  using Status = polyglot::Field<7, polyglot::Enum<int, size::Matched, polyglot::CaseStr<1, "OK">, polyglot::CaseStr<2, "+CREG: ">>>;
  using Frame = polyglot::Frame<Status, polyglot::Field<8, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>>;
  int expected = 0;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<7>() == expected);
    CHECK(data.get<8>() == 7);
  }};
  for (std::string_view input : {"OK\x07", "+CREG: \x07"})
  {
    ++expected;
    for (std::size_t count = 0; count < input.size(); ++count)
      CHECK(parser.process(ascii_bytes(input.substr(0, count))) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(parser.process(ascii_bytes(input)) == input.size());
  }
  CHECK(calls == 2);
}

TEST_CASE("parser matched Enum prefers the longest case in any order")
{
  using A = polyglot::CaseStr<1, "A">;
  using AB = polyglot::CaseStr<2, "AB">;
  using ABCD = polyglot::CaseStr<3, "ABCD">;

  check_matched<A, AB>("AB", 2, 2);
  check_matched<AB, A>("AB", 2, 2);
  check_matched<A, AB>("AX", 1, 1);
  check_matched<AB, A>("AX", 1, 1);

  // The longest case fails at its last byte, so the longest complete one remains.
  check_matched<A, AB, ABCD>("ABCX", 2, 2);
  check_matched<ABCD, AB, A>("ABCX", 2, 2);
}

TEST_CASE("parser matched Enum waits only for a case that is still possible")
{
  using A = polyglot::CaseStr<1, "A">;
  using AB = polyglot::CaseStr<2, "AB">;
  using Ok = polyglot::CaseStr<1, "OK">;
  using Creg = polyglot::CaseStr<2, "+CREG">;
  using Csq = polyglot::CaseStr<3, "+CSQ">;

  // A longer case that differs from the received bytes does not delay a complete one.
  check_matched<Ok, Creg>("OK", 2, 1);
  check_matched<Creg, Ok>("OK", 2, 1);

  check_matched<A, AB>("A", std::unexpected(polyglot::err::ID::FrameNotReady));
  check_matched<AB, A>("A", std::unexpected(polyglot::err::ID::FrameNotReady));
  check_matched<Creg, Csq>("", std::unexpected(polyglot::err::ID::FrameNotReady));
  check_matched<Creg, Csq>("+C", std::unexpected(polyglot::err::ID::FrameNotReady));

  check_matched<Creg, Csq>("+X", std::unexpected(polyglot::err::ID::FieldInvalidEnum));
  check_matched<Creg, Csq>("+CX", std::unexpected(polyglot::err::ID::FieldInvalidEnum));
}

TEST_CASE("parser matched Enum does not revise its case after a later failure")
{
  using Status = polyglot::Field<7, polyglot::Enum<int, size::Matched, polyglot::CaseStr<1, "A">, polyglot::CaseStr<2, "AB">>>;
  using Frame = polyglot::Frame<Status, polyglot::Stop<'B'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};
  CHECK(parser.process(ascii_bytes("ABC")) == std::unexpected(polyglot::err::ID::FieldInvalidStop));
  CHECK(calls == 0);
  CHECK(parser.process(ascii_bytes("ABB")) == 3);
  CHECK(calls == 1);
}

TEST_CASE("parser matched Enum considers only cases that fit its region")
{
  SECTION("the shorter case is complete at the end of the region")
  {
    using Status = polyglot::Field<7, polyglot::Enum<int, size::Matched, polyglot::CaseStr<1, "A">, polyglot::CaseStr<2, "AB">>>;
    using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, Status>;
    std::optional<int> received;
    polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) { received = data.get<7>(); }};
    CHECK(parser.process(ascii_bytes("\x02" "A")) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK_FALSE(received.has_value());
    CHECK(parser.process(ascii_bytes("\x01" "A")) == 2);
    CHECK(received == 1);
    CHECK(parser.process(ascii_bytes("\x01" "AB")) == 2);
    CHECK(received == 1);
    CHECK(parser.process(ascii_bytes("\x02" "AB")) == 3);
    CHECK(received == 2);
  }
  SECTION("no case fits")
  {
    using Status = polyglot::Field<7, polyglot::Enum<int, size::Matched, polyglot::CaseStr<2, "AB">>>;
    using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, Status>;
    std::size_t calls = 0;
    polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};
    CHECK(parser.process(ascii_bytes("\x01")) == std::unexpected(polyglot::err::ID::FieldInvalidEnum));
    CHECK(parser.process(ascii_bytes("\x01" "A")) == std::unexpected(polyglot::err::ID::FieldInvalidEnum));
    CHECK(calls == 0);
  }
  SECTION("the rest of the region belongs to the next field")
  {
    using Status = polyglot::Field<7, polyglot::Enum<int, size::Matched, polyglot::CaseStr<1, "A">, polyglot::CaseStr<2, "BCD">>>;
    using Frame = polyglot::Frame<polyglot::Length<1, 2, 1, U8>, Status, polyglot::Field<8, polyglot::Bytes<size::ToRegionEnd>>>;
    std::size_t calls = 0;
    polyglot::Parser parser{Frame{{}, {}, {}}, [&](const polyglot::FrameData<Frame>& data) {
      ++calls;
      CHECK(data.get<7>() == 2);
      CHECK(ascii_text(*data.get<8>()).compare("12") == 0);
    }};
    CHECK(parser.process(ascii_bytes("\x05" "BCD12")) == 6);
    CHECK(calls == 1);
  }
}

TEST_CASE("parser matched Enum must use its complete position")
{
  using Status = polyglot::Field<7, polyglot::Enum<int, size::Matched, polyglot::CaseStr<1, "OK">, polyglot::CaseStr<2, "OK12">>>;
  using Row = polyglot::Tuple<size::Terminated<'\n'>, polyglot::split::Delimited<','>, Status, polyglot::Field<8, polyglot::Bytes<size::ToRegionEnd>>>;
  using Frame = polyglot::Frame<polyglot::Field<1, Row>>;
  std::optional<int> received;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data) { received = data.get<1>().get<7>(); }};
  CHECK(parser.process(ascii_bytes("OK1,2\n")) == std::unexpected(polyglot::err::ID::FieldInvalidSize));
  CHECK_FALSE(received.has_value());
  CHECK(parser.process(ascii_bytes("OK,2\n")) == 5);
  CHECK(received == 1);
}

TEST_CASE("parser matched Enum uses its empty case when no other one can match")
{
  using Status = polyglot::Field<7, polyglot::Enum<int, size::Matched, polyglot::CaseStr<1, "+CSQ: ">, polyglot::CaseStr<0, "">>>;
  using Frame = polyglot::Frame<Status, polyglot::Field<8, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Stop<'\r', '\n'>>;
  std::optional<int> received;
  std::string text;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    received = data.get<7>();
    text = ascii_text(*data.get<8>());
  }};

  CHECK(parser.process(ascii_bytes("+CXY\r\n")) == 6);
  CHECK(received == 0);
  CHECK(text == "+CXY");

  received.reset();
  for (std::string_view input : {"", "+", "+CS", "+CSQ:", "+CSQ: ", "+CSQ: 21\r"})
    CHECK(parser.process(ascii_bytes(input)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  CHECK_FALSE(received.has_value());

  CHECK(parser.process(ascii_bytes("+CSQ: 21\r\n")) == 10);
  CHECK(received == 1);
  CHECK(text == "21");

  CHECK(parser.process(ascii_bytes("\r\n")) == 2);
  CHECK(received == 0);
  CHECK(text.empty());
}

TEST_CASE("parser List of matched Enums ends when an empty case makes no progress")
{
  using Items = polyglot::List<polyglot::Enum<int, size::Matched, polyglot::CaseStr<1, "A">, polyglot::CaseStr<0, "">>, 0, 3, size::ToRegionEnd, polyglot::split::Implicit>;
  using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, polyglot::Field<1, Items>>;
  std::size_t count = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) { count = data.get<1>().size(); }};
  CHECK(parser.process(ascii_bytes("\x02" "AX")) == std::unexpected(polyglot::err::ID::ContainerInvalidCount));
  CHECK(count == 0);
  CHECK(parser.process(ascii_bytes("\x02" "AA")) == 3);
  CHECK(count == 2);
}
