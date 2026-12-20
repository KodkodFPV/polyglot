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
using Error = polyglot::err::ID;

TEST_CASE("parser delivers typed replies and resets after a complete unknown Enum")
{
  enum class Reply { Ok, Error };
  using Status = polyglot::Field<2, polyglot::Enum<Reply, size::Terminated<'\n'>, polyglot::CaseByte<Reply::Ok, 'O', 'K'>, polyglot::CaseByte<Reply::Error, 'E', 'R', 'R'>>>;
  using Frame = polyglot::Frame<polyglot::Start<'$'>, Status>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    REQUIRE(data.get<2>().has_value());
    CHECK(data.get<2>().value() == (calls == 0 ? Reply::Ok : Reply::Error));
    ++calls;
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 4> invalid{'$', 'N', 'O', '\n'};
  CHECK(parser.process(std::span{invalid}.first(3)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidEnum));
  CHECK(calls == 0);
  const std::array<std::uint8_t, 9> replies{'$', 'O', 'K', '\n', '$', 'E', 'R', 'R', '\n'};
  REQUIRE(parser.process(replies) == 4);
  CHECK(calls == 1);
  CHECK(parser.process(std::span{replies}.subspan(4)) == 5);
  CHECK(calls == 2);
}

template<typename Policy>
void check_exact_enum(std::span<const std::uint8_t> valid, std::span<const std::uint8_t> invalid)
{
  using Status = polyglot::Field<7, polyglot::Enum<int, Policy, polyglot::CaseByte<1, 'A'>, polyglot::CaseByte<2, 'A', 0>>>;
  using Frame = polyglot::Frame<Status, polyglot::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<7>().value() == 2);
    REQUIRE(data.get<7>().has_value());
  }};
  REQUIRE(parser.ok());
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
  REQUIRE(parser.ok());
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

TEST_CASE("parser ToRegionEnd Enum uses Length and excludes a fixed suffix")
{
  using Status = polyglot::Field<7, polyglot::Enum<int, size::ToRegionEnd, polyglot::CaseByte<1, 'A'>, polyglot::CaseByte<2, 'A', 0>>>;
  using Frame = polyglot::Frame<polyglot::Length<1, 2, 1, U8>, Status, polyglot::Field<8, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<7>().value() == (calls == 1 ? 2 : 1));
    CHECK(data.get<8>().value() == 9);
  }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 5> first{3, 'A', 0, 9, 0xFF};
  CHECK(parser.process(std::span{first}.first(2)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  CHECK(calls == 0);
  CHECK(parser.process(first) == 4);
  const std::array<std::uint8_t, 3> second{2, 'A', 9};
  CHECK(parser.process(second) == second.size());
  CHECK(calls == 2);
}

template<typename Policy>
void check_empty_enum(std::span<const std::uint8_t> input)
{
  using Status = polyglot::Field<7, polyglot::Enum<int, Policy, polyglot::CaseByte<0>>>;
  using Frame = polyglot::Frame<Status, polyglot::Stop<'!'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const polyglot::FrameData<Frame>& data) {
    ++calls;
    CHECK(data.get<7>().value() == 0);
  }};
  REQUIRE(parser.ok());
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

TEST_CASE("parser terminated Enum consumes a separate identical frame delimiter")
{
  using Status = polyglot::Field<1, polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<1, 'A'>>>;
  using Frame = polyglot::Frame<Status, polyglot::Delimiter<';'>>;
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};
  REQUIRE(parser.ok());
  const std::array<std::uint8_t, 4> input{'A', ';', ';', 'X'};
  CHECK(parser.process(std::span{input}.first(2)) == std::unexpected(polyglot::err::ID::FrameNotReady));
  CHECK(calls == 0);
  CHECK(parser.process(input) == 3);
  CHECK(calls == 1);
}
