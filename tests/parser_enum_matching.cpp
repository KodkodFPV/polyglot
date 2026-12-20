#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
using Error = polyglot::err::ID;

template<typename Policy, typename... Cases>
void check_match(std::span<const std::uint8_t> input, std::expected<std::size_t, Error> expected, int value = 0)
{
  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Enum<int, Policy, Cases...>>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<1>().value() == value);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(input) == expected);
  CHECK(calls == (expected ? 1 : 0));
}

TEST_CASE("ShortestMatch follows sequence length independently of declaration order")
{
  using A = polyglot::CaseByte<1, 'A'>;
  using AB = polyglot::CaseByte<2, 'A', 'B'>;
  const std::array<std::uint8_t, 1> a{'A'};
  const std::array<std::uint8_t, 2> ab{'A', 'B'};
  const std::array<std::uint8_t, 2> ax{'A', 'X'};
  const std::array<std::uint8_t, 1> x{'X'};
  check_match<size::ShortestMatch, AB, A>({}, std::unexpected(polyglot::err::ID::FrameNotReady));
  check_match<size::ShortestMatch, AB, A>(a, 1, 1);
  check_match<size::ShortestMatch, AB, A>(ab, 1, 1);
  check_match<size::ShortestMatch, A, AB>(ab, 1, 1);
  check_match<size::ShortestMatch, AB, A>(ax, 1, 1);
  check_match<size::ShortestMatch, AB, A>(x, std::unexpected(polyglot::err::ID::FieldInvalidEnum));
}

TEST_CASE("LongestMatch follows sequence length independently of declaration order")
{
  using A = polyglot::CaseByte<1, 'A'>;
  using AB = polyglot::CaseByte<2, 'A', 'B'>;
  const std::array<std::uint8_t, 1> a{'A'};
  const std::array<std::uint8_t, 2> ab{'A', 'B'};
  const std::array<std::uint8_t, 2> ax{'A', 'X'};
  const std::array<std::uint8_t, 1> x{'X'};
  check_match<size::LongestMatch, A, AB>({}, std::unexpected(polyglot::err::ID::FrameNotReady));
  check_match<size::LongestMatch, A, AB>(a, std::unexpected(polyglot::err::ID::FrameNotReady));
  check_match<size::LongestMatch, A, AB>(ab, 2, 2);
  check_match<size::LongestMatch, AB, A>(ab, 2, 2);
  check_match<size::LongestMatch, A, AB>(ax, 1, 1);
  check_match<size::LongestMatch, A, AB>(x, std::unexpected(polyglot::err::ID::FieldInvalidEnum));
}

TEST_CASE("LongestMatch resumes a possible longer case in stable accumulated input")
{
  using Status = polyglot::Field<1, polyglot::Enum<int, size::LongestMatch, polyglot::CaseByte<3, 'A', 'B', 'C'>, polyglot::CaseByte<1, 'A'>, polyglot::CaseByte<2, 'A', 'B'>>>;
  using Frame = polyglot::Frame<Status>;
  std::size_t calls = 0;
  int selected = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    selected = data.get<1>().value();
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 4> input{'A', 'B', 'C', 'X'};
  for (std::size_t count = 0; count < 3; ++count)
  {
    CHECK(parser.process(std::span{input}.first(count)) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(parser.process(std::span{input}.first(count)) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(calls == 0);
  }
  CHECK(parser.process(input) == 3);
  CHECK(selected == 3);
  const std::array<std::uint8_t, 3> shorter{'A', 'B', 'X'};
  CHECK(parser.process(shorter) == 2);
  CHECK(selected == 2);
  CHECK(calls == 2);
}

TEST_CASE("matching Enum skips mismatching candidates before accepting a shorter sequence")
{
  const std::array<std::uint8_t, 2> input{'A', 'X'};
  check_match<size::LongestMatch, polyglot::CaseByte<3, 'B', 'C', 'D'>, polyglot::CaseByte<2, 'A', 'B'>, polyglot::CaseByte<1, 'A'>>(input, 1, 1);
  check_match<size::ShortestMatch, polyglot::CaseByte<3, 'B'>, polyglot::CaseByte<2, 'A', 'B'>, polyglot::CaseByte<1, 'A', 'X'>>(input, 2, 1);
}

TEST_CASE("ShortestMatch selects an empty case immediately even with available input")
{
  using Empty = polyglot::CaseByte<0>;
  using A = polyglot::CaseByte<1, 'A'>;
  const std::array<std::uint8_t, 1> input{'A'};
  check_match<size::ShortestMatch, A, Empty>({}, std::unexpected(polyglot::err::ID::FrameInvalidSize));
  check_match<size::ShortestMatch, A, Empty>(input, std::unexpected(polyglot::err::ID::FrameInvalidSize));

  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Enum<int, size::ShortestMatch, A, Empty>>, polyglot::Stop<'A'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<1>().value() == 0);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(input) == 1);
  CHECK(calls == 1);
}

TEST_CASE("LongestMatch uses an empty case only after excluding nonempty candidates")
{
  using Empty = polyglot::CaseByte<0>;
  using A = polyglot::CaseByte<1, 'A'>;
  const std::array<std::uint8_t, 1> a{'A'};
  const std::array<std::uint8_t, 1> x{'X'};
  check_match<size::LongestMatch, Empty, A>({}, std::unexpected(polyglot::err::ID::FrameNotReady));
  check_match<size::LongestMatch, Empty, A>(a, 1, 1);
  check_match<size::LongestMatch, Empty, A>(x, std::unexpected(polyglot::err::ID::FrameInvalidSize));
  check_match<size::LongestMatch, Empty>({}, std::unexpected(polyglot::err::ID::FrameInvalidSize));

  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Enum<int, size::LongestMatch, Empty, A>>, polyglot::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<1>().value() == 0);
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 1> marker{'!'};
  CHECK(parser.process(marker) == 1);
  CHECK(calls == 1);
}

TEST_CASE("zero-size frame rejection resets all field progress and skips delivery")
{
  using First = polyglot::Field<1, polyglot::Enum<int, size::ShortestMatch, polyglot::CaseByte<0>>>;
  using Second = polyglot::Field<2, polyglot::Enum<int, size::LongestMatch, polyglot::CaseByte<0>, polyglot::CaseByte<1, 'A'>>>;
  using Frame = polyglot::Frame<First, Second>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<1>().value() == 0);
    CHECK(data.get<2>().value() == 1);
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 1> empty_match{'X'};
  const std::array<std::uint8_t, 1> nonempty_match{'A'};
  for (int attempt = 0; attempt < 2; ++attempt)
  {
    CHECK(parser.process(empty_match) == std::unexpected(polyglot::err::ID::FrameInvalidSize));
    CHECK(calls == 0);
  }
  CHECK(parser.process(nonempty_match) == 1);
  CHECK(calls == 1);
}

TEST_CASE("ShortestMatch does not retry a longer case when the following marker fails")
{
  using Status = polyglot::Field<1, polyglot::Enum<int, size::ShortestMatch, polyglot::CaseByte<2, 'A', 'B'>, polyglot::CaseByte<1, 'A'>>>;
  using Frame = polyglot::Frame<Status, polyglot::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 3> invalid{'A', 'B', '!'};
  const std::array<std::uint8_t, 2> valid{'A', '!'};
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidStop));
  CHECK(calls == 0);
  CHECK(parser.process(valid) == 2);
  CHECK(calls == 1);
}

TEST_CASE("LongestMatch does not retry a shorter case to satisfy the following marker")
{
  using Status = polyglot::Field<1, polyglot::Enum<int, size::LongestMatch, polyglot::CaseByte<1, 'A'>, polyglot::CaseByte<2, 'A', 'B'>>>;
  using Frame = polyglot::Frame<Status, polyglot::Stop<'B'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<1>().value() == 2);
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 3> invalid{'A', 'B', '!'};
  CHECK(parser.process(std::span{invalid}.first(2)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  CHECK(calls == 0);
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidStop));
  CHECK(calls == 0);
  const std::array<std::uint8_t, 3> valid{'A', 'B', 'B'};
  CHECK(parser.process(valid) == 3);
  CHECK(calls == 1);
}
