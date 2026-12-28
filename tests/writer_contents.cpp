#include <catch2/catch_test_macros.hpp>

#include <polyglot/writer.hpp>
#include <polyglot/codec/binary_integer_be.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

#include "written.hpp"

#include <cstdint>
#include <array>
#include <expected>
#include <string>
#include <vector>

namespace size = polyglot::size;
namespace split = polyglot::split;
namespace match = polyglot::match;
using polyglot::set;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using u16 = polyglot::codec::bin::integer_le<std::uint16_t>;
using byte_vector = std::vector<std::uint8_t>;

namespace
{
  enum class id { command, speed, raw, group, number, sequence };

  template<id Id>
  using byte_field = polyglot::field<Id, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
  using speed_field = polyglot::field<id::speed, polyglot::value<std::uint16_t, size::fixed<2>, u16>>;
  using raw_field = polyglot::field<id::raw, polyglot::bytes<size::to_region_end>>;

  using speed = polyglot::content<match::equals<id::command, 1>, speed_field>;
  using raw = polyglot::content<match::equals<id::command, 2>, raw_field>;
  using unknown = polyglot::content<match::always, raw_field>;
  using command_frame = polyglot::frame<polyglot::length<2, 2, 1, u8>, byte_field<id::command>, polyglot::contents<speed, raw, unknown>>;
}

TEST_CASE("writer writes the named message and its key")
{
  CHECK(write_bytes<command_frame, speed>([](auto& data) { return data.fill(set<id::speed>(100)); }) == byte_vector{2, 1, 100, 0});
  CHECK(write_bytes<command_frame, raw>([](auto& data) { return data.fill(set<id::raw>(std::array<std::uint8_t, 3>{7, 8, 9})); }) == byte_vector{3, 2, 7, 8, 9});
}

TEST_CASE("writer calls the overload for the named message")
{
  struct fill_message
  {
    auto operator()(polyglot::frame_builder<command_frame, speed>& data) const { return data.fill(set<id::speed>(5)); }
    auto operator()(polyglot::frame_builder<command_frame, raw>& data) const { return data.fill(set<id::raw>(std::array<std::uint8_t, 1>{0xAA})); }
  };

  // The message without an overload can only not be written.
  polyglot::writer writer{command_frame{}, fill_message{}};
  std::array<std::uint8_t, 16> output{};

  const auto second = writer.process<raw>(output);
  REQUIRE(second);
  CHECK(byte_vector(second->begin(), second->end()) == byte_vector{1, 2, 0xAA});

  const auto first = writer.process<speed>(output);
  REQUIRE(first);
  CHECK(byte_vector(first->begin(), first->end()) == byte_vector{2, 1, 5, 0});
}

TEST_CASE("writer writes a key of several fields")
{
  using message = polyglot::content<match::all<match::equals<id::group, 1>, match::equals<id::number, 7>>, speed_field>;
  using other = polyglot::content<match::equals<id::group, 2>>;
  using frame = polyglot::frame<byte_field<id::group>, byte_field<id::number>, byte_field<id::sequence>, polyglot::contents<message, other>, polyglot::stop<3>>;

  CHECK(write_bytes<frame, message>([](auto& data) { return data.fill(set<id::speed>(258), set<id::sequence>(5)); }) == byte_vector{1, 7, 5, 2, 1, 3});

  // The second message fixes only one of the fields.
  CHECK(write_bytes<frame, other>([](auto& data) { return data.fill(set<id::number>(9), set<id::sequence>(5)); }) == byte_vector{2, 9, 5, 3});
}

TEST_CASE("writer lets the callback give the header of a message without conditions")
{
  CHECK(write_bytes<command_frame, unknown>([](auto& data) { return data.fill(set<id::command>(9), set<id::raw>(std::array<std::uint8_t, 1>{0xFF})); }) == byte_vector{1, 9, 0xFF});

  // The header may also be that of another message.
  CHECK(write_bytes<command_frame, unknown>([](auto& data) { return data.fill(set<id::command>(1), set<id::raw>(std::array<std::uint8_t, 1>{0xFF})); }) == byte_vector{1, 1, 0xFF});
}

TEST_CASE("writer needs a call of fill for a message without fields to give")
{
  using empty = polyglot::content<match::equals<id::command, 1>>;
  using frame = polyglot::frame<byte_field<id::command>, polyglot::contents<empty>, polyglot::stop<3>>;

  CHECK(write_bytes<frame, empty>([](auto& data) { return data.fill(); }) == byte_vector{1, 3});
}

TEST_CASE("writer writes a key in the type of its field")
{
  // The keys are an int constant for a character, and an enumerator.
  using letter_field = polyglot::field<1, polyglot::enumeration<char, size::fixed<1>, polyglot::case_byte<'A', 'A'>, polyglot::case_byte<'B', 'B'>>>;
  using letter = polyglot::content<match::equals<1, 66>>;
  using letter_frame = polyglot::frame<letter_field, polyglot::contents<letter>, polyglot::stop<';'>>;
  CHECK(write_text<letter_frame, letter>([](auto& data) { return data.fill(); }) == "B;");

  enum class line_key { ok, quality };
  using key_field = polyglot::field<1, polyglot::enumeration<line_key, size::matched, polyglot::case_str<line_key::ok, "OK">, polyglot::case_str<line_key::quality, "+CSQ: ">>>;
  using quality = polyglot::content<match::equals<1, line_key::quality>, polyglot::field<2, polyglot::value<std::uint8_t, size::to_region_end, polyglot::codec::ascii::decimal<std::uint8_t>>>>;
  using line_frame = polyglot::frame<key_field, polyglot::contents<quality>, polyglot::stop<'\r', '\n'>>;
  CHECK(write_text<line_frame, quality>([](auto& data) { return data.fill(set<2>(21)); }) == "+CSQ: 21\r\n");
}

TEST_CASE("writer writes containers in a message")
{
  using number = polyglot::value<std::uint16_t, size::to_region_end, polyglot::codec::ascii::decimal<std::uint16_t>>;
  using numbers = polyglot::content<match::equals<id::command, '#'>, polyglot::field<id::raw, polyglot::list<number, 0, 4, size::to_region_end, split::delimited<','>>>>;
  using frame = polyglot::frame<byte_field<id::command>, polyglot::contents<numbers>, polyglot::stop<'\n'>>;

  CHECK(write_text<frame, numbers>([](auto& data) { return data.fill(set<id::raw>(std::array{1, 2, 3})); }) == "#1,2,3\n");
}

TEST_CASE("writer puts a key into the named quotes")
{
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>>;
  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>>;
  using decimal = polyglot::codec::ascii::decimal<std::uint8_t>;

  using quoted_key = polyglot::field<1, polyglot::value<std::uint8_t, size::quoted<double_quote, brackets>, decimal>>;
  using message = polyglot::content<match::equals<1, 7>, byte_field<id::raw>>;
  using quoted_frame = polyglot::frame<quoted_key, polyglot::contents<message>>;
  CHECK(write_bytes<quoted_frame, message>([](auto& data) { return data.fill(set<1, double_quote>(), set<id::raw>(9)); }) == byte_vector{'"', '7', '"', 9});
  CHECK(write_bytes<quoted_frame, message>([](auto& data) { return data.fill(set<id::raw>(9), set<1, brackets>()); }) == byte_vector{'[', '7', ']', 9});

  // A quotable key can also stand without quotes. The length shows where it ends then.
  using quotable_key = polyglot::field<1, polyglot::value<std::uint8_t, size::quotable<double_quote>, decimal>>;
  using quotable_frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, quotable_key, polyglot::contents<message>>;
  CHECK(write_bytes<quotable_frame, message>([](auto& data) { return data.fill(set<1, double_quote>(), set<id::raw>(9)); }) == byte_vector{3, '"', '7', '"', 9});
  CHECK(write_bytes<quotable_frame, message>([](auto& data) { return data.fill(set<id::raw>(9)); }) == byte_vector{1, '7', 9});

  // Only the first of the two keys stands in quotes.
  enum class verb { get, put };
  using verb_field = polyglot::field<2, polyglot::enumeration<verb, size::quoted<double_quote>, polyglot::case_str<verb::get, "GET">, polyglot::case_str<verb::put, "PUT">>>;
  using put = polyglot::content<match::all<match::equals<2, verb::put>, match::equals<id::command, 3>>>;
  using verb_frame = polyglot::frame<verb_field, byte_field<id::command>, byte_field<id::sequence>, polyglot::contents<put>>;
  CHECK(write_bytes<verb_frame, put>([](auto& data) { return data.fill(set<id::sequence>(5), set<2, double_quote>()); }) == byte_vector{'"', 'P', 'U', 'T', '"', 3, 5});
}
