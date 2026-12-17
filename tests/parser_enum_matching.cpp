#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>
#include <expected>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;
using Error = polyglot::err::ID;

template<typename Policy, typename... Cases>
void check_match(std::span<const std::uint8_t> input, std::expected<std::size_t, Error> expected, int value = 0)
{
  using Frame = polyglot::schema::Frame<field::Enum<int, 1, Policy, Cases...>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::schema::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get_enum<1>() == value);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(input) == expected);
  CHECK(calls == (expected ? 1 : 0));
}

TEST_CASE("ShortestMatch follows sequence length independently of declaration order")
{
  using A = field::Case<1, 'A'>;
  using AB = field::Case<2, 'A', 'B'>;
  const std::array<std::uint8_t, 1> a{'A'};
  const std::array<std::uint8_t, 2> ab{'A', 'B'};
  const std::array<std::uint8_t, 2> ax{'A', 'X'};
  const std::array<std::uint8_t, 1> x{'X'};
  check_match<size::ShortestMatch, AB, A>({}, std::unexpected(Error::FrameNotReady));
  check_match<size::ShortestMatch, AB, A>(a, 1, 1);
  check_match<size::ShortestMatch, AB, A>(ab, 1, 1);
  check_match<size::ShortestMatch, A, AB>(ab, 1, 1);
  check_match<size::ShortestMatch, AB, A>(ax, 1, 1);
  check_match<size::ShortestMatch, AB, A>(x, std::unexpected(Error::FieldInvalidEnum));
}

TEST_CASE("LongestMatch follows sequence length independently of declaration order")
{
  using A = field::Case<1, 'A'>;
  using AB = field::Case<2, 'A', 'B'>;
  const std::array<std::uint8_t, 1> a{'A'};
  const std::array<std::uint8_t, 2> ab{'A', 'B'};
  const std::array<std::uint8_t, 2> ax{'A', 'X'};
  const std::array<std::uint8_t, 1> x{'X'};
  check_match<size::LongestMatch, A, AB>({}, std::unexpected(Error::FrameNotReady));
  check_match<size::LongestMatch, A, AB>(a, std::unexpected(Error::FrameNotReady));
  check_match<size::LongestMatch, A, AB>(ab, 2, 2);
  check_match<size::LongestMatch, AB, A>(ab, 2, 2);
  check_match<size::LongestMatch, A, AB>(ax, 1, 1);
  check_match<size::LongestMatch, A, AB>(x, std::unexpected(Error::FieldInvalidEnum));
}

TEST_CASE("LongestMatch resumes a possible longer case in stable accumulated input")
{
  using Status = field::Enum<int, 1, size::LongestMatch, field::Case<3, 'A', 'B', 'C'>, field::Case<1, 'A'>, field::Case<2, 'A', 'B'>>;
  using Frame = polyglot::schema::Frame<Status>;
  std::size_t calls = 0;
  int selected = 0;
  polyglot::Parser parser{Frame{{}}, [&](const polyglot::schema::FrameData<Frame>& data) {
    ++calls;
    selected = data.get_enum<1>();
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 4> input{'A', 'B', 'C', 'X'};
  for (std::size_t count = 0; count < 3; ++count)
  {
    CHECK(parser.process(std::span{input}.first(count)) == std::unexpected(Error::FrameNotReady));
    CHECK(parser.process(std::span{input}.first(count)) == std::unexpected(Error::FrameNotReady));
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
  check_match<size::LongestMatch, field::Case<3, 'B', 'C', 'D'>, field::Case<2, 'A', 'B'>, field::Case<1, 'A'>>(input, 1, 1);
  check_match<size::ShortestMatch, field::Case<3, 'B'>, field::Case<2, 'A', 'B'>, field::Case<1, 'A', 'X'>>(input, 2, 1);
}

TEST_CASE("ShortestMatch selects an empty case immediately even with available input")
{
  using Empty = field::Case<0>;
  using A = field::Case<1, 'A'>;
  const std::array<std::uint8_t, 1> input{'A'};
  check_match<size::ShortestMatch, A, Empty>({}, std::unexpected(Error::FrameInvalidSize));
  check_match<size::ShortestMatch, A, Empty>(input, std::unexpected(Error::FrameInvalidSize));

  using Frame = polyglot::schema::Frame<field::Enum<int, 1, size::ShortestMatch, A, Empty>, field::Stop<'A'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::schema::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get_enum<1>() == 0);
  }};
  REQUIRE(parser.ok());
  CHECK(parser.process(input) == 1);
  CHECK(calls == 1);
}

TEST_CASE("LongestMatch uses an empty case only after excluding nonempty candidates")
{
  using Empty = field::Case<0>;
  using A = field::Case<1, 'A'>;
  const std::array<std::uint8_t, 1> a{'A'};
  const std::array<std::uint8_t, 1> x{'X'};
  check_match<size::LongestMatch, Empty, A>({}, std::unexpected(Error::FrameNotReady));
  check_match<size::LongestMatch, Empty, A>(a, 1, 1);
  check_match<size::LongestMatch, Empty, A>(x, std::unexpected(Error::FrameInvalidSize));
  check_match<size::LongestMatch, Empty>({}, std::unexpected(Error::FrameInvalidSize));

  using Frame = polyglot::schema::Frame<field::Enum<int, 1, size::LongestMatch, Empty, A>, field::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::schema::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get_enum<1>() == 0);
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 1> marker{'!'};
  CHECK(parser.process(marker) == 1);
  CHECK(calls == 1);
}

TEST_CASE("zero-size frame rejection resets all field progress and skips delivery")
{
  using First = field::Enum<int, 1, size::ShortestMatch, field::Case<0>>;
  using Second = field::Enum<int, 2, size::LongestMatch, field::Case<0>, field::Case<1, 'A'>>;
  using Frame = polyglot::schema::Frame<First, Second>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::schema::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get_enum<1>() == 0);
    CHECK(data.get_enum<2>() == 1);
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 1> empty_match{'X'};
  const std::array<std::uint8_t, 1> nonempty_match{'A'};
  for (int attempt = 0; attempt < 2; ++attempt)
  {
    CHECK(parser.process(empty_match) == std::unexpected(Error::FrameInvalidSize));
    CHECK(calls == 0);
  }
  CHECK(parser.process(nonempty_match) == 1);
  CHECK(calls == 1);
}

TEST_CASE("ShortestMatch does not retry a longer case when the following marker fails")
{
  using Status = field::Enum<int, 1, size::ShortestMatch, field::Case<2, 'A', 'B'>, field::Case<1, 'A'>>;
  using Frame = polyglot::schema::Frame<Status, field::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 3> invalid{'A', 'B', '!'};
  const std::array<std::uint8_t, 2> valid{'A', '!'};
  CHECK(parser.process(invalid) == std::unexpected(Error::FieldInvalidStop));
  CHECK(calls == 0);
  CHECK(parser.process(valid) == 2);
  CHECK(calls == 1);
}

TEST_CASE("LongestMatch does not retry a shorter case to satisfy the following marker")
{
  using Status = field::Enum<int, 1, size::LongestMatch, field::Case<1, 'A'>, field::Case<2, 'A', 'B'>>;
  using Frame = polyglot::schema::Frame<Status, field::Stop<'B'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::schema::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get_enum<1>() == 2);
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 3> invalid{'A', 'B', '!'};
  CHECK(parser.process(std::span{invalid}.first(2)) == std::unexpected(Error::FrameNotReady));
  CHECK(calls == 0);
  CHECK(parser.process(invalid) == std::unexpected(Error::FieldInvalidStop));
  CHECK(calls == 0);
  const std::array<std::uint8_t, 3> valid{'A', 'B', 'B'};
  CHECK(parser.process(valid) == 3);
  CHECK(calls == 1);
}
