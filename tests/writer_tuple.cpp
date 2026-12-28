#include <catch2/catch_test_macros.hpp>

#include <polyglot/writer.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "written.hpp"

#include <cstdint>
#include <string_view>
#include <optional>
#include <expected>
#include <vector>

namespace size = polyglot::size;
namespace split = polyglot::split;
using polyglot::set;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using byte_vector = std::vector<std::uint8_t>;

namespace
{
  using byte = polyglot::value<std::uint8_t, size::fixed<1>, u8>;
  using number = polyglot::value<std::uint16_t, size::to_region_end, polyglot::codec::ascii::decimal<std::uint16_t>>;
  using text = polyglot::value<std::string_view, size::to_region_end, polyglot::codec::ascii::text>;

  template<typename Policy, typename Split, typename... Fields>
  using row_frame = polyglot::frame<polyglot::field<0, polyglot::tuple<Policy, Split, Fields...>>>;

  using numbers = row_frame<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, number>, polyglot::field<2, number>, polyglot::field<3, number>>;
  using named = row_frame<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, text>, polyglot::field<2, number>>;
}

TEST_CASE("writer orders the fields by the schema")
{
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<2>(42), set<1>("home"))); }) == "home,42\n");
}

TEST_CASE("writer puts separators and a terminator around the members")
{
  using frame = row_frame<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, text>, polyglot::field<2, number>, polyglot::field<3, number>>;
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<0>(set<1>("home"), set<2>(1), set<3>(42))); }) == "home,1,42\n");

  using long_marks = row_frame<size::terminated<'\r', '\n'>, split::delimited<':', ':'>, polyglot::field<1, number>, polyglot::field<2, number>>;
  CHECK(write_text<long_marks>([](auto& data) { return data.fill(set<0>(set<1>(1), set<2>(2))); }) == "1::2\r\n");

  using single = row_frame<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, number>>;
  CHECK(write_text<single>([](auto& data) { return data.fill(set<0>(set<1>(1))); }) == "1\n");
}

TEST_CASE("writer writes a tuple in a tuple")
{
  // The members of the point and of the tuple around it share their IDs.
  using point = polyglot::tuple<size::fixed<2>, split::implicit, polyglot::field<1, byte>, polyglot::field<2, byte>>;
  using frame = row_frame<size::dynamic<1, u8>, split::implicit, polyglot::field<1, point>, polyglot::field<2, byte>>;
  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<0>(set<2>(9), set<1>(set<2>(6), set<1>(5)))); }) == byte_vector{3, 5, 6, 9});
}

TEST_CASE("writer takes the members of a tuple as references")
{
  const std::string_view name = "home";
  std::uint16_t code = 1;
  auto fill = [&](auto& data) { return data.fill(set<0>(set<1>(name), set<2>(code))); };

  CHECK(write_text<named>(fill) == "home,1\n");
  code = 2;
  CHECK(write_text<named>(fill) == "home,2\n");
}

TEST_CASE("writer does not search values for separators")
{
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<1>("Kyiv, UA"), set<2>(42))); }) == "Kyiv, UA,42\n");
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<1>(""), set<2>(42))); }) == ",42\n");
}

TEST_CASE("writer omits a member")
{
  CHECK(write_text<numbers>([](auto& data) { return data.fill(set<0>(set<1>(12), set<2>(std::nullopt), set<3>(34))); }) == "12,,34\n");
  CHECK(write_text<numbers>([](auto& data) { return data.fill(set<0>(set<1>(std::nullopt), set<2>(std::nullopt), set<3>(std::nullopt))); }) == ",,\n");

  // The markers of the member are omitted as well.
  using inner = polyglot::tuple<size::terminated<';'>, split::delimited<'/'>, polyglot::field<1, number>, polyglot::field<2, number>>;
  using nested = row_frame<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, inner>, polyglot::field<2, number>>;
  CHECK(write_text<nested>([](auto& data) { return data.fill(set<0>(set<1>(set<1>(1), set<2>(2)), set<2>(3))); }) == "1/2;,3\n");
  CHECK(write_text<nested>([](auto& data) { return data.fill(set<0>(set<1>(std::nullopt), set<2>(3))); }) == ",3\n");
}

TEST_CASE("writer takes a member from an optional value")
{
  auto write = [](const std::optional<int>& value) { return write_text<numbers>([&](auto& data) { return data.fill(set<0>(set<1>(12), set<2>(value), set<3>(34))); }); };

  CHECK(write(5) == "12,5,34\n");
  CHECK(write(std::nullopt) == "12,,34\n");
  CHECK(write(70000) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(write_text<numbers>([](auto& data) { return data.fill(set<0>(set<1>(12), set<2>(std::optional{std::uint16_t{5}}), set<3>(34))); }) == "12,5,34\n");
}

TEST_CASE("writer returns the first error inside a tuple")
{
  CHECK(write_text<named>([](auto& data) { return data.fill(set<0>(set<1>("\x80"), set<2>(70000))); }) == std::unexpected(polyglot::err::id::codec_invalid_character));

  auto write = [](std::size_t room) { return write_text<named>([](auto& data) { return data.fill(set<0>(set<1>("home"), set<2>(42))); }, room); };
  CHECK(write(8) == "home,42\n");
  for (std::size_t room = 0; room < 8; ++room)
    CHECK(write(room) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("writer rejects a tuple whose only member is omitted")
{
  using single = row_frame<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, number>>;
  auto write = [](const std::optional<int>& value) { return write_text<single>([&](auto& data) { return data.fill(set<0>(set<1>(value))); }); };

  CHECK(write(5) == "5\n");
  CHECK(write(std::nullopt) == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(write_text<single>([](auto& data) { return data.fill(set<0>(set<1>(std::nullopt))); }) == std::unexpected(polyglot::err::id::container_invalid_count));

  // The tuple itself can be omitted.
  using inner = polyglot::tuple<size::to_region_end, split::delimited<'/'>, polyglot::field<1, number>>;
  using outer = row_frame<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, inner>, polyglot::field<2, number>>;
  CHECK(write_text<outer>([](auto& data) { return data.fill(set<0>(set<1>(std::nullopt), set<2>(3))); }) == ",3\n");
  CHECK(write_text<outer>([](auto& data) { return data.fill(set<0>(set<1>(set<1>(std::nullopt)), set<2>(3))); }) == std::unexpected(polyglot::err::id::container_invalid_count));
}
