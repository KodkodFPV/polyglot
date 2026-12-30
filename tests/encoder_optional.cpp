#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/encoder.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"
#include "checksum.hpp"
#include "written.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <string_view>
#include <optional>
#include <expected>
#include <string>

namespace size = polyglot::size;
namespace split = polyglot::split;
using polyglot::set;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

namespace
{
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;
  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>>;

  using number = polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>;
  using text = polyglot::value<std::string_view, size::implicit, polyglot::codec::ascii::text>;
  using quoted_text = polyglot::value<std::string_view, size::quoted<double_quote>, polyglot::codec::ascii::text>;

  using comma = split::delimited<','>;
  using line = size::terminated<'\n'>;

  template<auto Id, typename Element>
  using optional = polyglot::optional<polyglot::field<Id, Element>>;

  template<typename... Fields>
  using row_frame = polyglot::frame<polyglot::field<0, polyglot::tuple<line, comma, Fields...>>>;

  using named = row_frame<polyglot::field<1, number>, optional<2, text>, optional<3, number>>;
  using numbers = row_frame<polyglot::field<1, number>, optional<2, number>, optional<3, number>>;

  using maybe = std::optional<int>;

  // Writes three numbers, some of which may be omitted, and checks that the decoder reads them back.
  template<typename Frame>
  std::expected<std::string, polyglot::err::id> write_numbers(maybe first, maybe second, maybe third)
  {
    const auto written = write_text<Frame>([&](auto& data) { return data.fill(set<0>(set<1>(first), set<2>(second), set<3>(third))); });
    REQUIRE(written.has_value());

    std::size_t calls = 0;
    polyglot::decoder decoder{Frame{}, [&](const polyglot::frame_data<Frame>& data)
    {
      ++calls;
      const auto fields = data.template get<0>();
      CHECK(fields.template get<1>() == first);
      CHECK(fields.template get<2>() == second);
      CHECK(fields.template get<3>() == third);
    }};
    CHECK(decoder.process(ascii_bytes(*written)) == written->size());
    CHECK(calls == 1);

    return written;
  }
}

TEST_CASE("encoder optional leaves out omitted fields at the end")
{
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>("abc"), set<3>(7))); }) == "5,abc,7\n");
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>("abc"), set<3>(std::nullopt))); }) == "5,abc\n");
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<3>(std::nullopt), set<2>(std::nullopt), set<1>(5))); }) == "5\n");
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>(std::optional<std::string_view>{}), set<3>(7))); }) == "5,,7\n");

  // An optional value inside another one is omitted at either level.
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>(std::nullopt), set<3>(std::optional<maybe>{maybe{}}))); }) == "5\n");
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>(std::nullopt), set<3>(std::optional<maybe>{maybe{7}}))); }) == "5,,7\n");
}

TEST_CASE("encoder optional writes what the decoder reads back")
{
  CHECK(write_numbers<numbers>(1, 2, 3) == "1,2,3\n");
  CHECK(write_numbers<numbers>(1, 2, std::nullopt) == "1,2\n");
  CHECK(write_numbers<numbers>(1, std::nullopt, 3) == "1,,3\n");
  CHECK(write_numbers<numbers>(1, std::nullopt, std::nullopt) == "1\n");
  CHECK(write_numbers<numbers>(std::nullopt, 2, 3) == ",2,3\n");
  CHECK(write_numbers<numbers>(std::nullopt, 2, std::nullopt) == ",2\n");
  CHECK(write_numbers<numbers>(std::nullopt, std::nullopt, 3) == ",,3\n");

  // Without any bytes, the decoder would miss the first field.
  CHECK(write_numbers<numbers>(std::nullopt, std::nullopt, std::nullopt) == ",\n");
}

TEST_CASE("encoder optional keeps the separator of a field without the marker")
{
  using pair = row_frame<polyglot::field<1, number>, polyglot::field<2, number>, optional<3, number>>;
  CHECK(write_numbers<pair>(5, std::nullopt, std::nullopt) == "5,\n");
  CHECK(write_numbers<pair>(5, std::nullopt, 7) == "5,,7\n");
  CHECK(write_numbers<pair>(std::nullopt, std::nullopt, std::nullopt) == ",\n");

  using plain = row_frame<polyglot::field<1, number>, polyglot::field<2, number>, polyglot::field<3, number>>;
  CHECK(write_numbers<plain>(5, std::nullopt, std::nullopt) == "5,,\n");
}

TEST_CASE("encoder optional writes a tuple without positions")
{
  using open = row_frame<optional<1, number>, optional<2, number>, optional<3, number>>;
  CHECK(write_numbers<open>(std::nullopt, std::nullopt, std::nullopt) == "\n");
  CHECK(write_numbers<open>(1, std::nullopt, std::nullopt) == "1\n");
  CHECK(write_numbers<open>(std::nullopt, 2, std::nullopt) == ",2\n");
  CHECK(write_numbers<open>(std::nullopt, std::nullopt, 3) == ",,3\n");

  using single = row_frame<optional<1, number>>;
  CHECK(write_text<single>([](auto& data) { return data.fill(set<0>(set<1>(std::nullopt))); }) == "\n");
  CHECK(write_text<single>([](auto& data) { return data.fill(set<0>(set<1>(5))); }) == "5\n");
}

TEST_CASE("encoder optional needs a position around a tuple without positions")
{
  using inner = polyglot::tuple<size::implicit, split::delimited<'/'>, optional<1, number>, optional<2, number>>;
  auto write = []<typename Frame>(Frame) { return write_text<Frame>([](auto& data) { return data.fill(set<0>(set<1>(set<1>(std::nullopt), set<2>(std::nullopt)))); }); };
  auto parse = []<typename Frame>(Frame frame, std::string_view input)
  {
    polyglot::decoder decoder{frame, [](const auto& data) { CHECK(!data.template get<0>().template get<1>().template get<1>().has_value()); }};
    return decoder.process(ascii_bytes(input));
  };

  // If the field with the tuple is optional too, everything can be left out.
  using open = row_frame<optional<1, inner>>;
  CHECK(write(open{}) == "\n");
  CHECK(parse(open{}, "\n") == 1);

  // Otherwise the tuple around it needs this position, which empty content does not have.
  using closed = row_frame<polyglot::field<1, inner>>;
  CHECK(write(closed{}) == "\n");
  CHECK(parse(closed{}, "\n") == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("encoder optional keeps the first position of a tuple without bytes")
{
  using texts = row_frame<polyglot::field<1, text>, optional<2, number>>;
  CHECK(write_text<texts>([](auto& data) { return data.fill(set<0>(set<1>(""), set<2>(std::nullopt))); }) == ",\n");
  CHECK(write_text<texts>([](auto& data) { return data.fill(set<0>(set<1>(std::nullopt), set<2>(std::nullopt))); }) == ",\n");
  CHECK(write_text<texts>([](auto& data) { return data.fill(set<0>(set<1>("a"), set<2>(std::nullopt))); }) == "a\n");

  // A value is given, even if it takes no bytes.
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>(""), set<3>(std::nullopt))); }) == "5,\n");

  // A tuple with one position has no separator to write.
  using single = row_frame<polyglot::field<1, number>>;
  CHECK(write_text<single>([](auto& data) { return data.fill(set<0>(set<1>(std::nullopt))); }) == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("encoder optional leaves out containers and quotes")
{
  using list = polyglot::list<number, 0, 4, size::quoted<brackets>, split::delimited<'|'>>;
  using frame = row_frame<polyglot::field<1, number>, optional<2, quoted_text>, optional<3, list>>;
  const std::array values{1, 6};
  CHECK(write_text<frame>([&](auto& data) { return data.fill(set<0>(set<1>(5), set<2, double_quote>("a,b"), set<3, brackets>(values))); }) == "5,\"a,b\",[1|6]\n");
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>(std::nullopt), set<3>(std::nullopt))); }) == "5\n");
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2, double_quote>(""), set<3, brackets>(std::nullopt))); }) == "5,\"\"\n");

  // A given tuple has a position, even if all its own fields are omitted.
  using inner = polyglot::tuple<size::implicit, split::delimited<'/'>, optional<1, number>, optional<2, number>>;
  using outer = row_frame<polyglot::field<1, number>, optional<2, inner>>;
  CHECK(write_text<outer>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>(set<1>(1), set<2>(std::nullopt)))); }) == "5,1\n");
  CHECK(write_text<outer>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>(set<1>(std::nullopt), set<2>(std::nullopt)))); }) == "5,\n");
  CHECK(write_text<outer>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>(std::nullopt))); }) == "5\n");

  // Each element of a list ends on its own.
  using point = polyglot::tuple<size::implicit, split::delimited<'/'>, polyglot::field<1, number>, optional<2, number>>;
  using points = polyglot::frame<polyglot::field<0, polyglot::list<point, 0, 4, line, comma>>>;
  CHECK(write_text<points>([](auto& data)
  {
    return data.fill(set<0>([](auto& list)
    {
      list.append(set<1>(1), set<2>(std::nullopt));
      list.append(set<1>(2), set<2>(3));
    }));
  }) == "1,2/3\n");
}

TEST_CASE("encoder optional keeps the framing around a shorter tuple")
{
  using row = polyglot::tuple<size::implicit, comma, polyglot::field<1, number>, optional<2, number>, optional<3, quoted_text>>;
  using frame = polyglot::frame<polyglot::start<'@'>, polyglot::length<2, 2, 1, u8>, polyglot::field<0, row>, polyglot::checksum<std::uint8_t, 1, 0, 2, u8, checksum8>, polyglot::stop<';'>>;

  std::size_t calls = 0;
  for (const maybe second : {maybe{}, maybe{12}})
    for (const std::optional<std::string_view> third : {std::optional<std::string_view>{}, std::optional<std::string_view>{"a,\"b\""}})
    {
      auto write = [&](std::size_t room) { return write_bytes<frame>([&](auto& data) { return data.fill(set<0>(set<1>(5), set<2>(second), set<3, double_quote>(third))); }, room); };

      const auto written = write(64);
      REQUIRE(written.has_value());

      polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
      {
        ++calls;
        std::array<char, 16> buffer;
        const auto fields = data.get<0>();
        CHECK(fields.get<1>() == 5);
        CHECK(fields.get<2>() == second);
        CHECK(fields.get<3>(buffer) == (third ? std::expected<std::string_view, polyglot::err::id>{*third} : std::unexpected(polyglot::err::id::field_omitted)));
      }};
      CHECK(decoder.process(*written) == written->size());

      // The output has room for exactly this frame.
      CHECK(write(written->size()) == written);
      CHECK(write(written->size() - 1) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
    }
  CHECK(calls == 4);

  // The owed separators take room as well.
  auto write = [](std::size_t room) { return write_text<numbers>([](auto& data) { return data.fill(set<0>(set<1>(5), set<2>(std::nullopt), set<3>(7))); }, room); };
  CHECK(write(5) == "5,,7\n");
  for (std::size_t room = 0; room < 5; ++room)
    CHECK(write(room) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}
