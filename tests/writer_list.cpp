#include <catch2/catch_test_macros.hpp>

#include <polyglot/writer.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "written.hpp"

#include <cstdint>
#include <cstddef>
#include <ranges>
#include <array>
#include <string_view>
#include <optional>
#include <expected>
#include <stdexcept>
#include <string>
#include <vector>

namespace size = polyglot::size;
namespace split = polyglot::split;
using polyglot::set;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using i16 = polyglot::codec::bin::integer_le<std::int16_t>;
using byte_vector = std::vector<std::uint8_t>;

namespace
{
  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>>;
  using number = polyglot::value<std::uint16_t, size::to_region_end, polyglot::codec::ascii::decimal<std::uint16_t>>;
  using text = polyglot::value<std::string_view, size::to_region_end, polyglot::codec::ascii::text>;

  using numbers = polyglot::list<number, 0, 8, size::quoted<brackets>, split::delimited<','>>;
  using numbers_frame = polyglot::frame<polyglot::field<1, numbers>>;

  enum class record_id { channel, signal };

  using channel_field = polyglot::field<record_id::channel, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
  using signal_field = polyglot::field<record_id::signal, polyglot::value<std::int16_t, size::fixed<2>, i16>>;
  using record = polyglot::tuple<size::fixed<3>, split::implicit, channel_field, signal_field>;
  using records_frame = polyglot::frame<polyglot::field<1, polyglot::list<record, 0, 8, size::dynamic<1, u8>, split::implicit>>>;

  template<typename Element, std::size_t MinNum, std::size_t MaxNum>
  using line_frame = polyglot::frame<polyglot::field<1, polyglot::list<Element, MinNum, MaxNum, size::terminated<'\n'>, split::delimited<','>>>>;

  // Writes a list in brackets from this source.
  template<typename Source>
  std::expected<std::string, polyglot::err::id> write_numbers(Source&& source)
  {
    return write_text<numbers_frame>([&](auto& data) { data.fill(set<1, brackets>(source)); });
  }

  void append_squares(polyglot::list_builder<numbers>& list)
  {
    for (std::uint16_t i = 1; i <= 3; ++i)
      list.append(i * i);
  }
}

TEST_CASE("writer takes a list from a range")
{
  CHECK(write_numbers(std::array{1, 2, 3}) == "[1,2,3]");
  CHECK(write_numbers(std::vector<std::uint16_t>{1, 2, 3}) == "[1,2,3]");
  CHECK(write_numbers(std::views::iota(1, 4) | std::views::transform([](int i) { return 10 * i; })) == "[10,20,30]");
}

TEST_CASE("writer takes a list from a function")
{
  CHECK(write_numbers([](auto& list)
  {
    for (int i = 1; i <= 3; ++i)
      list.append(i);
  }) == "[1,2,3]");

  CHECK(write_numbers(append_squares) == "[1,4,9]");
  CHECK(write_numbers(&append_squares) == "[1,4,9]");
}

TEST_CASE("writer calls the function of a list once")
{
  int calls = 0;
  CHECK(write_numbers([&](polyglot::list_builder<numbers>& list)
  {
    ++calls;
    list.append(calls);
  }) == "[1]");
  CHECK(calls == 1);
}

TEST_CASE("writer writes an empty list")
{
  CHECK(write_numbers(std::vector<int>{}) == "[]");
  CHECK(write_numbers([](auto&) {}) == "[]");
}

TEST_CASE("writer appends tuples behind a prefix")
{
  CHECK(write_bytes<records_frame>([](auto& data)
  {
    data.fill(set<1>([](auto& records)
    {
      records.append(set<record_id::signal>(-50), set<record_id::channel>(1));
      records.append(set<record_id::channel>(2), set<record_id::signal>(-70));
    }));
  }) == byte_vector{6, 1, 0xCE, 0xFF, 2, 0xBA, 0xFF});
}

TEST_CASE("writer appends lists in tuples")
{
  using inner = polyglot::list<number, 0, 4, size::quoted<brackets>, split::delimited<'|'>>;
  using element = polyglot::tuple<size::to_region_end, split::delimited<','>, polyglot::field<1, number>, polyglot::field<2, inner>>;
  using frame = polyglot::frame<polyglot::field<1, polyglot::list<element, 0, 4, size::to_region_end, split::delimited<';'>>>, polyglot::stop<'\n'>>;

  CHECK(write_text<frame>([](auto& data)
  {
    data.fill(set<1>([](auto& elements)
    {
      elements.append(set<1>(1), set<2, brackets>(std::array{1, 6}));
      elements.append(set<2, brackets>([](auto&) {}), set<1>(2));
    }));
  }) == "1,[1|6];2,[]\n");
}

TEST_CASE("writer appends lists to a list")
{
  using inner = polyglot::list<number, 1, 4, size::terminated<';'>, split::delimited<','>>;
  using frame = polyglot::frame<polyglot::field<1, polyglot::list<inner, 0, 4, size::terminated<'\n'>, split::implicit>>>;

  CHECK(write_text<frame>([](auto& data) { data.fill(set<1>(std::vector<std::vector<int>>{{1, 2}, {3}})); }) == "1,2;3;\n");
  CHECK(write_text<frame>([](auto& data)
  {
    data.fill(set<1>([](auto& rows)
    {
      for (int row = 1; row <= 2; ++row)
        rows.append([&](auto& cells) { cells.append(row); });
    }));
  }) == "1;2;\n");
}

TEST_CASE("writer rejects a wrong number of elements")
{
  auto write = [](std::size_t count)
  {
    const auto from_range = write_text<line_frame<number, 2, 8>>([&](auto& data) { data.fill(set<1>(std::vector<int>(count, 7))); });
    const auto from_function = write_text<line_frame<number, 2, 8>>([&](auto& data)
    {
      data.fill(set<1>([&](auto& list)
      {
        for (std::size_t i = 0; i < count; ++i)
          list.append(7);
      }));
    });
    CHECK(from_range == from_function);

    return from_range;
  };

  CHECK(write(0) == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(write(1) == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(write(2) == "7,7\n");
  CHECK(write(8) == "7,7,7,7,7,7,7,7\n");
  CHECK(write(9) == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(write(500) == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("writer omits elements and containers")
{
  using optional_number = std::optional<int>;
  CHECK(write_text<line_frame<number, 0, 8>>([](auto& data) { data.fill(set<1>(std::array<optional_number, 3>{1, std::nullopt, 3})); }) == "1,,3\n");
  CHECK(write_text<line_frame<number, 0, 8>>([](auto& data)
  {
    data.fill(set<1>([](auto& list)
    {
      list.append(1);
      list.append(std::nullopt);
      list.append(3);
    }));
  }) == "1,,3\n");

  // Omitted elements count.
  CHECK(write_text<line_frame<number, 3, 3>>([](auto& data) { data.fill(set<1>(std::array<optional_number, 3>{})); }) == ",,\n");

  using row = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, number>, polyglot::field<2, numbers>, polyglot::field<3, number>>;
  CHECK(write_text<polyglot::frame<polyglot::field<0, row>>>([](auto& data) { data.fill(set<0>(set<1>(1), set<2>(std::nullopt), set<3>(2))); }) == "1,,2\n");
}

TEST_CASE("writer needs an element only until append returns")
{
  CHECK(write_text<line_frame<text, 0, 8>>([](auto& data)
  {
    data.fill(set<1>([](auto& list)
    {
      std::array<char, 2> buffer;
      for (const char letter : {'a', 'b'})
      {
        buffer.fill(letter);
        list.append(std::string_view{buffer.data(), buffer.size()});
      }
    }));
  }) == "aa,bb\n");
}

TEST_CASE("writer returns the first error of a list")
{
  CHECK(write_numbers(std::array{1, 70000, 3}) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  // The element fails before the list is found to be too short.
  CHECK(write_text<line_frame<text, 2, 8>>([](auto& data) { data.fill(set<1>(std::array{"\x80"})); }) == std::unexpected(polyglot::err::id::codec_invalid_character));

  auto write = [](std::size_t room) { return write_text<numbers_frame>([](auto& data) { data.fill(set<1, brackets>(std::array{1, 22, 333})); }, room); };
  CHECK(write(10) == "[1,22,333]");
  for (std::size_t room = 0; room < 10; ++room)
    CHECK(write(room) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("writer returns no frame after an exception in fill")
{
  auto fail = [](auto& list)
  {
    list.append(1);
    throw std::runtime_error{"no more numbers"};
  };

  CHECK(write_text<numbers_frame>([&](auto& data) { CHECK_THROWS_AS(data.fill(set<1, brackets>(fail)), std::runtime_error); }) == std::unexpected(polyglot::err::id::field_omitted));

  // A complete frame of an earlier call does not come back.
  CHECK(write_text<numbers_frame>([&](auto& data)
  {
    data.fill(set<1, brackets>(std::array{1, 2}));
    CHECK_THROWS_AS(data.fill(set<1, brackets>(fail)), std::runtime_error);
  }) == std::unexpected(polyglot::err::id::field_omitted));

  CHECK(write_text<numbers_frame>([&](auto& data)
  {
    CHECK_THROWS_AS(data.fill(set<1, brackets>(fail)), std::runtime_error);
    data.fill(set<1, brackets>(std::array{5}));
  }) == "[5]");

  polyglot::writer writer{numbers_frame{}, [&](auto& data) { data.fill(set<1, brackets>(fail)); }};
  std::array<std::uint8_t, 16> output{};
  CHECK_THROWS_AS(writer.process(output), std::runtime_error);
}

TEST_CASE("writer returns no frame if a list function catches the exception of an element")
{
  using readings = polyglot::list<polyglot::value<std::uint8_t, size::fixed<1>, u8>, 0, 8, size::dynamic<1, u8>, split::implicit>;
  using device = polyglot::tuple<size::dynamic<1, u8>, split::implicit, channel_field, polyglot::field<record_id::signal, readings>>;
  using frame = polyglot::frame<polyglot::field<1, polyglot::list<device, 0, 4, size::dynamic<1, u8>, split::implicit>>>;

  // The element of the broken device is left without its prefixes, although the other devices are complete.
  auto write = [](int broken)
  {
    return write_bytes<frame>([&](auto& data)
    {
      data.fill(set<1>([&](auto& devices)
      {
        for (int id = 1; id <= 3; ++id)
        {
          auto read = [&](auto& list)
          {
            list.append(id);
            if (id == broken)
              throw std::runtime_error{"no reading"};
          };

          try
          {
            devices.append(set<record_id::channel>(id), set<record_id::signal>(read));
          }
          catch (const std::runtime_error&)
          {
          }
        }
      }));
    });
  };

  CHECK(write(0) == byte_vector{12, 3, 1, 1, 1, 3, 2, 1, 2, 3, 3, 1, 3});
  for (int broken = 1; broken <= 3; ++broken)
    CHECK(write(broken) == std::unexpected(polyglot::err::id::field_omitted));
}

TEST_CASE("writer reads no more of a range than it needs")
{
  std::size_t reads = 0;
  auto values = std::views::iota(0, 1000) | std::views::transform([&](int i) { ++reads; return i % 10; });

  CHECK(write_text<line_frame<number, 0, 4>>([&](auto& data) { data.fill(set<1>(values)); }) == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(reads == 5);
}

TEST_CASE("writer rejects a list whose only element is omitted")
{
  using optional_number = std::optional<int>;
  auto write = [](const std::vector<optional_number>& values)
  {
    const auto from_range = write_text<line_frame<number, 0, 4>>([&](auto& data) { data.fill(set<1>(values)); });
    const auto from_function = write_text<line_frame<number, 0, 4>>([&](auto& data)
    {
      data.fill(set<1>([&](auto& list)
      {
        for (const auto& value : values)
          list.append(value);
      }));
    });
    CHECK(from_range == from_function);

    return from_range;
  };

  CHECK(write({std::nullopt}) == std::unexpected(polyglot::err::id::container_invalid_count));

  // Other lists show how many positions they have.
  CHECK(write({}) == "\n");
  CHECK(write({5}) == "5\n");
  CHECK(write({std::nullopt, std::nullopt}) == ",\n");
  CHECK(write({5, std::nullopt}) == "5,\n");
}

TEST_CASE("writer does not compare a prefix with the terminator around it")
{
  using prefixed = polyglot::value<std::string_view, size::dynamic<1, u8>, polyglot::codec::ascii::text>;
  using frame = polyglot::frame<polyglot::field<1, polyglot::list<prefixed, 0, 4, size::terminated<'\n'>, split::implicit>>>;

  // Ten bytes have the prefix 0A.
  CHECK(write_text<frame>([](auto& data) { data.fill(set<1>(std::array{"abcdefghij"})); }) == "\nabcdefghij\n");
}
