#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

TEST_CASE("parser resumes an accumulated frame at every split position")
{
  using Frame = polyglot::Frame<polyglot::Start<0x02>, polyglot::Length<2, 2, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Checksum<std::uint8_t, 1, 2, 2, U8, checksum8>, polyglot::Stop<0x03>>;
  const std::array<std::uint8_t, 6> input{0x02, 2, 0x41, 0x42, 0x83, 0x03};

  for (std::size_t split = 0; split < input.size(); ++split)
  {
    CAPTURE(split);
    std::size_t calls = 0;
    polyglot::Parser parser{Frame{{}, {}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
    {
      ++calls;
      const auto payload = data.get<1>().value();
      CHECK(payload.data() == input.data() + 2);
      CHECK(payload.size() == 2);
      CHECK(std::ranges::equal(payload, std::span{input}.subspan(2, 2)));
    }};
    CHECK(parser.process(std::span{input}.first(split)) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(calls == 0);
    // Repeating the same prefix must neither advance nor deliver a partial frame.
    CHECK(parser.process(std::span{input}.first(split)) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(calls == 0);
    CHECK(parser.process(input) == input.size());
    CHECK(calls == 1);
  }
}

TEST_CASE("parser accepts a frame moved to another buffer between calls")
{
  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Dynamic<1, U8>>>, polyglot::Field<2, polyglot::Bytes<size::Terminated<';'>>>, polyglot::Stop<'!'>>;
  const std::array<std::uint8_t, 6> moved{2, 'A', 'B', 'C', ';', '!'};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    // Every view refers to the buffer of the successful call.
    CHECK(data.get<1>().value().data() == moved.data() + 1);
    CHECK(data.get<1>().value().size() == 2);
    CHECK(data.get<2>().value().data() == moved.data() + 3);
    CHECK(data.get<2>().value().size() == 1);
  }};

  // Both fields are already parsed here, and only the stop marker is missing.
  std::array<std::uint8_t, 5> partial{2, 'A', 'B', 'C', ';'};
  CHECK(parser.process(partial) == std::unexpected(polyglot::err::ID::FrameNotReady));
  CHECK(calls == 0);

  // The application reuses the first buffer before the frame is complete.
  partial.fill(0xFF);
  CHECK(parser.process(moved) == moved.size());
  CHECK(calls == 1);
}

TEST_CASE("parser delivers one frame per call from concatenated input")
{
  using Frame = polyglot::Frame<polyglot::Start<0x02>, polyglot::Length<2, 2, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Checksum<std::uint8_t, 1, 2, 2, U8, checksum8>, polyglot::Stop<0x03>>;
  const std::array<std::uint8_t, 11> input{0x02, 2, 0x41, 0x42, 0x83, 0x03, 0x02, 1, 0x43, 0x43, 0x03};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get<1>().value().size() == (calls == 1 ? 2 : 1));
    CHECK(data.get<1>().value().data() == input.data() + (calls == 1 ? 2 : 8));
  }};
  const auto first = parser.process(input);
  REQUIRE(first == 6);
  CHECK(calls == 1);
  CHECK(parser.process(std::span{input}.subspan(*first)) == 5);
  CHECK(calls == 2);
}

TEST_CASE("parser waits for split local prefixes and multi-byte terminators")
{
  using U16 = polyglot::codec::bin::IntegerLE<std::uint16_t>;
  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::Dynamic<2, U16>>>, polyglot::Field<2, polyglot::Bytes<size::Terminated<'\r', '\n'>>>, polyglot::Field<3, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, polyglot::Stop<'!'>>;
  const std::array<std::uint8_t, 9> input{2, 0, 'A', 'B', 'C', '\r', '\n', 7, '!'};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get<1>().value().data() == input.data() + 2);
    CHECK(data.get<1>().value().size() == 2);
    CHECK(data.get<2>().value().data() == input.data() + 4);
    CHECK(data.get<2>().value().size() == 1);
    CHECK(data.get<3>().value() == 7);
  }};
  for (std::size_t count = 0; count < input.size(); ++count)
  {
    CAPTURE(count);
    CHECK(parser.process(std::span{input}.first(count)) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(calls == 0);
  }
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser resolves ToRegionEnd before fixed suffix fields and a delimiter")
{
  using Frame = polyglot::Frame<polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Field<2, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, polyglot::Stop<0x03>, polyglot::Delimiter<0x0A>>;
  const std::array<std::uint8_t, 5> input{0x41, 0x42, 0x55, 0x03, 0x0A};
  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}}, [&](const polyglot::FrameData<Frame>& data)
  {
    ++calls;
    CHECK(data.get<1>().value().size() == 2);
    CHECK(data.get<2>().value() == 0x55);
  }};

  SECTION("delimiter must arrive before delivery")
  {
    CHECK(parser.process(std::span{input}.first(4)) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(calls == 0);
    CHECK(parser.process(input) == input.size());
    CHECK(calls == 1);
  }
  SECTION("a missing scanned stop keeps waiting")
  {
    // Stop supplies the end of the ToRegionEnd field here, so its absence is not yet an error.
    const std::array<std::uint8_t, 5> without_stop{0x41, 0x42, 0x55, 0x04, 0x0A};
    CHECK(parser.process(without_stop) == std::unexpected(polyglot::err::ID::FrameNotReady));
    CHECK(calls == 0);
    CHECK(parser.process(input) == input.size());
    CHECK(calls == 1);
  }
  SECTION("the first marker occurrence ends the region without backtracking")
  {
    // The payload contains the stop byte, so the byte after it is checked as the delimiter.
    const std::array<std::uint8_t, 6> marker_in_payload{0x41, 0x03, 0x42, 0x55, 0x03, 0x0A};
    CHECK(parser.process(marker_in_payload) == std::unexpected(polyglot::err::ID::FieldInvalidDelimiter));
    CHECK(calls == 0);
    CHECK(parser.process(input) == input.size());
    CHECK(calls == 1);
  }
  SECTION("boundary before the fixed suffix cannot define a valid length")
  {
    const std::array<std::uint8_t, 2> invalid{0x03, 0x0A};
    CHECK(parser.process(invalid) == std::unexpected(polyglot::err::ID::FieldInvalidLength));
    CHECK(calls == 0);
    CHECK(parser.process(input) == input.size());
    CHECK(calls == 1);
  }
}
