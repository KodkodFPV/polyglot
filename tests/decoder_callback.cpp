#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

TEST_CASE("decoder delivers a validated frame once to its registered callback")
{
  using frame = polyglot::frame<polyglot::start<2>, polyglot::field<7, polyglot::bytes<size::fixed<2>>>, polyglot::field<8, polyglot::value<std::uint8_t, size::fixed<1>, u8>>, polyglot::stop<3>>;
  const std::array<std::uint8_t, 5> input{2, 0x41, 0x42, 9, 3};
  std::size_t calls = 0;

  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(data.get<7>().value().data() == input.data() + 1);
    CHECK(data.get<7>().value().size() == 2);
    CHECK(data.get<8>().value() == 9);
    return 42;
  }};

  CHECK(decoder.process(std::span{input}.first(4)) == std::unexpected(polyglot::err::decoder::frame_not_ready));
  CHECK(calls == 0);
  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 1);

  auto invalid = input;
  invalid.back() = 4;
  CHECK(decoder.process(invalid) == std::unexpected(polyglot::err::field::invalid_stop));
  CHECK(calls == 1);

  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 2);
}

TEST_CASE("decoder stays usable after its callback throws")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::fixed<1>>>>;
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const auto& data)
  {
    ++calls;
    CHECK(data.template get<1>().value().front() == calls);
    if (calls == 1)
      throw 7;
  }};

  const std::array<std::uint8_t, 1> first{1};
  const std::array<std::uint8_t, 1> second{2};
  CHECK_THROWS_AS(decoder.process(first), int);
  CHECK(decoder.process(second) == second.size());
  CHECK(calls == 2);
}

TEST_CASE("decoder delivers only after length and checksum validation")
{
  using frame = polyglot::frame<polyglot::start<2>, polyglot::length<2, 2, 1, u8>, polyglot::field<1, polyglot::bytes<size::fixed<2>>>, polyglot::checksum<std::uint8_t, 1, 2, 2, u8, checksum8>, polyglot::stop<3>>;
  const std::array<std::uint8_t, 6> valid{2, 2, 'A', 'B', 0x83, 3};
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const auto&) { ++calls; }};

  auto invalid = valid;
  SECTION("wrong length")
  {
    invalid[1] = 1;
    CHECK(decoder.process(invalid) == std::unexpected(polyglot::err::field::invalid_length));
  }
  SECTION("wrong checksum")
  {
    invalid[4] = 0x82;
    CHECK(decoder.process(invalid) == std::unexpected(polyglot::err::field::invalid_checksum));
  }
  CHECK(calls == 0);
  CHECK(decoder.process(valid) == valid.size());
  CHECK(calls == 1);
}

TEST_CASE("decoder returns the codec error of a length and of a checksum")
{
  using decimal = polyglot::codec::ascii::decimal<std::uint8_t>;
  std::size_t calls = 0;
  SECTION("length codec failure")
  {
    using frame = polyglot::frame<polyglot::length<1, 1, 1, decimal>, polyglot::field<1, polyglot::bytes<size::implicit>>>;
    polyglot::decoder decoder{frame{}, [&](const auto&) { ++calls; }};
    const std::array<std::uint8_t, 1> invalid{'x'};
    const std::array<std::uint8_t, 2> valid{'1', 7};
    CHECK(decoder.process(invalid) == std::unexpected(polyglot::err::codec::invalid_character));
    CHECK(calls == 0);
    CHECK(decoder.process(valid) == valid.size());
  }
  SECTION("checksum codec failure")
  {
    using frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::fixed<1>>>, polyglot::checksum<std::uint8_t, 1, 0, 0, decimal, checksum8>>;
    polyglot::decoder decoder{frame{}, [&](const auto&) { ++calls; }};
    const std::array<std::uint8_t, 2> invalid{7, 'x'};
    const std::array<std::uint8_t, 2> valid{7, '7'};
    CHECK(decoder.process(invalid) == std::unexpected(polyglot::err::codec::invalid_character));
    CHECK(calls == 0);
    CHECK(decoder.process(valid) == valid.size());
  }
  CHECK(calls == 1);
}
