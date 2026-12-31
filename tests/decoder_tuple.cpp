#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <cstddef>
#include <array>
#include <span>
#include <expected>

namespace size = polyglot::size;
namespace split = polyglot::split;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using i16 = polyglot::codec::bin::integer_le<std::int16_t>;

TEST_CASE("decoder tuple parses implicit members in wire order")
{
  using channel = polyglot::field<1, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
  using signal = polyglot::field<2, polyglot::value<std::int16_t, size::fixed<2>, i16>>;
  using record = polyglot::tuple<size::fixed<3>, split::implicit, channel, signal>;
  using frame = polyglot::frame<polyglot::field<10, record>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(data.get<10>().get<1>() == 7);
    CHECK(data.get<10>().get<2>() == 513);
  }};

  const std::array<std::uint8_t, 3> input{7, 0x01, 0x02};
  for (std::size_t count = 0; count < input.size(); ++count)
  {
    CAPTURE(count);
    CHECK(decoder.process(std::span{input}.first(count)) == std::unexpected(polyglot::err::decoder::frame_not_ready));
  }
  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("decoder tuple reserves a fixed suffix after an implicit size::implicit element")
{
  using body = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, polyglot::bytes<size::implicit>>, polyglot::field<2, polyglot::value<std::uint8_t, size::fixed<1>, u8>>>;
  using frame = polyglot::frame<polyglot::field<10, body>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(data.get<10>().get<2>() == 0x55);
  }};

  const std::array<std::uint8_t, 4> payload{3, 'A', 'B', 0x55};
  CHECK(decoder.process(payload) == payload.size());
  CHECK(calls == 1);

  // An empty size::implicit element stays valid while the suffix still fits.
  const std::array<std::uint8_t, 2> empty_remainder{1, 0x55};
  CHECK(decoder.process(empty_remainder) == empty_remainder.size());
  CHECK(calls == 2);

  // The content cannot hold the reserved suffix at all.
  const std::array<std::uint8_t, 1> too_short{0};
  CHECK(decoder.process(too_short) == std::unexpected(polyglot::err::decoder::invalid_size));
  CHECK(calls == 2);
}

TEST_CASE("decoder tuple must exhaust its content")
{
  using body = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, polyglot::bytes<size::fixed<2>>>>;
  using frame = polyglot::frame<polyglot::field<10, body>>;

  polyglot::decoder decoder{frame{}, [](const auto&) {}};

  const std::array<std::uint8_t, 3> exact{2, 'A', 'B'};
  CHECK(decoder.process(exact) == exact.size());

  const std::array<std::uint8_t, 4> trailing{3, 'A', 'B', 'C'};
  CHECK(decoder.process(trailing) == std::unexpected(polyglot::err::decoder::invalid_size));
}

TEST_CASE("decoder tuple nests containers and keeps local IDs")
{
  using inner = polyglot::tuple<size::fixed<2>, split::implicit, polyglot::field<1, polyglot::bytes<size::fixed<2>>>>;
  using outer = polyglot::tuple<size::fixed<3>, split::implicit, polyglot::field<1, inner>, polyglot::field<2, polyglot::value<std::uint8_t, size::fixed<1>, u8>>>;
  using frame = polyglot::frame<polyglot::field<1, outer>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<1>().get<1>().get<1>().has_value());
    CHECK(data.get<1>().get<1>().get<1>()->size() == 2);
    CHECK(data.get<1>().get<2>() == 9);
  }};

  const std::array<std::uint8_t, 3> input{'A', 'B', 9};
  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("decoder tuple uses a known content completely")
{
  using part = polyglot::tuple<size::fixed<2>, split::implicit, polyglot::field<1, polyglot::bytes<size::dynamic<1, u8>>>>;
  using parts = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, polyglot::bytes<size::fixed<2>>>, polyglot::field<2, part>>;
  using frame = polyglot::frame<polyglot::field<10, parts>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(data.get<10>().get<1>()->size() == 2);
    CHECK(data.get<10>().get<2>().get<1>()->size() == 1);
  }};

  // The second part holds a one-byte prefix and its single value byte.
  const std::array<std::uint8_t, 5> input{4, 'A', 'B', 1, 'C'};
  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 1);

  // A prefix of zero leaves one byte unused.
  const std::array<std::uint8_t, 5> unused{4, 'A', 'B', 0, 'C'};
  CHECK(decoder.process(unused) == std::unexpected(polyglot::err::decoder::invalid_size));
  CHECK(calls == 1);

  // The content must hold both parts completely.
  const std::array<std::uint8_t, 4> partial{3, 'A', 'B', 1};
  CHECK(decoder.process(partial) == std::unexpected(polyglot::err::decoder::invalid_size));
  CHECK(calls == 1);
}
