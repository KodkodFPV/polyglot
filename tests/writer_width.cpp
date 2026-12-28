#include <catch2/catch_test_macros.hpp>

#include <polyglot/writer.hpp>
#include <polyglot/codec/binary_integer_be.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "written.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <string_view>
#include <expected>
#include <vector>

namespace size = polyglot::size;
namespace split = polyglot::split;
using polyglot::set;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using byte_vector = std::vector<std::uint8_t>;

namespace
{
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;
  using wide_quote = size::quote<size::sequence<'<', '<'>, size::sequence<'>', '>'>>;

  using byte = polyglot::value<std::uint8_t, size::fixed<1>, u8>;
  using rest = polyglot::bytes<size::to_region_end>;
  using number = polyglot::value<std::uint32_t, size::to_region_end, polyglot::codec::bin::integer_be<std::uint32_t>>;

  template<typename Policy>
  using text = polyglot::value<std::string_view, Policy, polyglot::codec::ascii::text>;

  template<typename Policy>
  using decimal = polyglot::value<std::uint16_t, Policy, polyglot::codec::ascii::decimal<std::uint16_t>>;

  // One slot of N bytes with this element.
  template<std::size_t N, typename Element>
  using slot_frame = polyglot::frame<polyglot::field<0, polyglot::tuple<size::fixed<N>, split::fixed<N>, polyglot::field<1, Element>>>>;

  template<typename Frame, typename Quote = void, typename Value>
  std::expected<byte_vector, polyglot::err::id> write_slot(Value&& value)
  {
    return write_bytes<Frame>([&](auto& data) { return data.fill(set<0>(set<1, Quote>(value))); });
  }

  constexpr auto invalid_size = std::unexpected(polyglot::err::id::field_invalid_size);
}

TEST_CASE("writer fills a value up to its slot")
{
  CHECK(write_slot<slot_frame<4, text<size::to_region_end>>>("ab") == byte_vector{'a', 'b', 0, 0});
  CHECK(write_slot<slot_frame<4, text<size::to_region_end>>>("abcd") == byte_vector{'a', 'b', 'c', 'd'});
  CHECK(write_slot<slot_frame<4, text<size::to_region_end>>>("abcde") == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  CHECK(write_slot<slot_frame<4, decimal<size::to_region_end>>>(42) == byte_vector{'4', '2', 0, 0});
  CHECK(write_slot<slot_frame<2, decimal<size::to_region_end>>>(100) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("writer gives a binary value the width of its slot")
{
  CHECK(write_slot<slot_frame<3, number>>(258) == byte_vector{0, 1, 2});
  CHECK(write_slot<slot_frame<1, number>>(258) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("writer gives a binary value the width that a prefix, a terminator, or quotes leave")
{
  using be32 = polyglot::codec::bin::integer_be<std::uint32_t>;
  using prefixed = polyglot::value<std::uint32_t, size::dynamic<1, u8>, be32>;
  using terminated = polyglot::value<std::uint32_t, size::terminated<';'>, be32>;
  using enclosed = polyglot::value<std::uint32_t, size::quoted<double_quote, wide_quote>, be32>;

  CHECK(write_slot<slot_frame<4, prefixed>>(258) == byte_vector{3, 0, 1, 2});
  CHECK(write_slot<slot_frame<4, terminated>>(258) == byte_vector{0, 1, 2, ';'});
  CHECK(write_slot<slot_frame<5, enclosed>, double_quote>(258) == byte_vector{'"', 0, 1, 2, '"'});
  CHECK(write_slot<slot_frame<5, enclosed>, wide_quote>(7) == byte_vector{'<', '<', 7, '>', '>'});

  // The remaining width decides which values fit. Quotes that leave no room for a value are reported by the slot.
  CHECK(write_slot<slot_frame<5, enclosed>, wide_quote>(258) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(write_slot<slot_frame<4, enclosed>, wide_quote>(7) == invalid_size);

  // Without a known width, the codec decides.
  CHECK(write_bytes<polyglot::frame<polyglot::field<1, prefixed>>>([](auto& data) { return data.fill(set<1>(258)); }) == byte_vector{4, 0, 0, 1, 2});
}

TEST_CASE("writer gives the only position of a delimited container its size")
{
  using tuple = polyglot::tuple<size::fixed<3>, split::delimited<','>, polyglot::field<1, number>>;
  CHECK(write_bytes<polyglot::frame<polyglot::field<0, tuple>>>([](auto& data) { return data.fill(set<0>(set<1>(258))); }) == byte_vector{0, 1, 2});

  using list = polyglot::list<number, 0, 1, size::fixed<3>, split::delimited<','>>;
  CHECK(write_bytes<polyglot::frame<polyglot::field<1, list>>>([](auto& data) { return data.fill(set<1>([](polyglot::list_builder<list>& builder) { builder.append(258); })); }) == byte_vector{0, 1, 2});

  // Several positions share the size, so none of them has a known one.
  using pair = polyglot::tuple<size::fixed<5>, split::delimited<','>, polyglot::field<1, decimal<size::to_region_end>>, polyglot::field<2, decimal<size::to_region_end>>>;
  using pair_frame = polyglot::frame<polyglot::field<0, pair>>;
  CHECK(write_text<pair_frame>([](auto& data) { return data.fill(set<0>(set<1>(12), set<2>(34))); }) == "12,34");
  CHECK(write_text<pair_frame>([](auto& data) { return data.fill(set<0>(set<1>(1), set<2>(34))); }) == invalid_size);

  // A binary value therefore keeps the width of its type beside another member.
  using mixed = polyglot::tuple<size::fixed<6>, split::delimited<','>, polyglot::field<1, polyglot::bytes<size::fixed<2>>>, polyglot::field<2, number>>;
  CHECK(write_bytes<polyglot::frame<polyglot::field<0, mixed>>>([](auto& data) { return data.fill(set<0>(set<1>(std::array<std::uint8_t, 2>{'a', 'b'}), set<2>(258))); }) == invalid_size);
}

TEST_CASE("writer rejects an element that does not fill its slot")
{
  CHECK(write_slot<slot_frame<4, rest>>(std::array<std::uint8_t, 4>{1, 2, 3, 4}) == byte_vector{1, 2, 3, 4});
  CHECK(write_slot<slot_frame<4, rest>>(std::array<std::uint8_t, 3>{1, 2, 3}) == invalid_size);
  CHECK(write_slot<slot_frame<4, rest>>(std::array<std::uint8_t, 5>{1, 2, 3, 4, 5}) == invalid_size);

  // A prefix or a terminator tells the end, so the rest of the slot would not belong to the element.
  CHECK(write_slot<slot_frame<4, text<size::dynamic<1, u8>>>>("abc") == byte_vector{3, 'a', 'b', 'c'});
  CHECK(write_slot<slot_frame<4, text<size::dynamic<1, u8>>>>("ab") == invalid_size);
  CHECK(write_slot<slot_frame<4, text<size::terminated<';'>>>>("abc") == byte_vector{'a', 'b', 'c', ';'});
  CHECK(write_slot<slot_frame<4, text<size::terminated<';'>>>>("ab") == invalid_size);

  using state = polyglot::enumeration<int, size::to_region_end, polyglot::case_str<1, "ON">, polyglot::case_str<2, "OFF">>;
  CHECK(write_slot<slot_frame<3, state>>(2) == byte_vector{'O', 'F', 'F'});
  CHECK(write_slot<slot_frame<3, state>>(1) == invalid_size);
}

TEST_CASE("writer does not fill a slot inside quotes")
{
  using frame = slot_frame<6, text<size::quotable<double_quote, wide_quote>>>;

  CHECK(write_slot<frame>("ab") == byte_vector{'a', 'b', 0, 0, 0, 0});
  CHECK(write_slot<frame, double_quote>("abcd") == byte_vector{'"', 'a', 'b', 'c', 'd', '"'});
  CHECK(write_slot<frame, double_quote>("ab") == invalid_size);
  CHECK(write_slot<frame, wide_quote>("ab") == byte_vector{'<', '<', 'a', 'b', '>', '>'});
  CHECK(write_slot<slot_frame<2, text<size::quotable<double_quote, wide_quote>>>, wide_quote>("") == invalid_size);
}

TEST_CASE("writer rejects a container that does not fill its size")
{
  using record = polyglot::tuple<size::fixed<2>, split::implicit, polyglot::field<1, byte>, polyglot::field<2, byte>>;
  using frame = polyglot::frame<polyglot::field<1, polyglot::list<record, 0, 3, size::fixed<6>, split::implicit>>>;
  auto write = [](int count)
  {
    return write_bytes<frame>([&](auto& data)
    {
      return data.fill(set<1>([&](auto& records)
      {
        for (int i = 0; i < count; ++i)
          records.append(set<1>(i), set<2>(9));
      }));
    });
  };

  CHECK(write(3) == byte_vector{0, 9, 1, 9, 2, 9});
  CHECK(write(2) == invalid_size);
  CHECK(write(0) == invalid_size);
  CHECK(write(4) == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("writer gives the rest of a known size to one member")
{
  // The size of the tuple leaves four bytes between the two fixed members.
  using known = polyglot::tuple<size::fixed<6>, split::implicit, polyglot::field<1, byte>, polyglot::field<2, text<size::to_region_end>>, polyglot::field<3, byte>>;
  using frame = polyglot::frame<polyglot::field<0, known>>;
  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<0>(set<1>(1), set<2>("ab"), set<3>(3))); }) == byte_vector{1, 'a', 'b', 0, 0, 3});

  // The slot states the size of the inner tuple, and its quotes take a part of it.
  using inner = polyglot::tuple<size::quoted<double_quote>, split::implicit, polyglot::field<1, byte>, polyglot::field<2, number>>;
  CHECK(write_bytes<slot_frame<6, inner>>([](auto& data) { return data.fill(set<0>(set<1, double_quote>(set<1>(7), set<2>(258)))); }) == byte_vector{'"', 7, 0, 1, 2, '"'});

  // A prefix of a fixed width leaves a known size as well.
  using prefixed = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, byte>, polyglot::field<2, number>>;
  CHECK(write_bytes<slot_frame<4, prefixed>>([](auto& data) { return data.fill(set<0>(set<1>(set<1>(7), set<2>(258)))); }) == byte_vector{3, 7, 1, 2});
}

TEST_CASE("writer reports named quotes that leave a wrong size")
{
  // The schema is valid, because the element can stand in the other quotes. These take the whole slot, or more than it has.
  using inner = polyglot::tuple<size::quoted<double_quote, wide_quote>, split::implicit, polyglot::field<1, number>>;
  auto write = []<typename Frame, typename Quote>() { return write_bytes<Frame>([](auto& data) { return data.fill(set<0>(set<1, Quote>(set<1>(258)))); }); };

  CHECK(write.operator()<slot_frame<4, inner>, double_quote>() == byte_vector{'"', 1, 2, '"'});
  CHECK(write.operator()<slot_frame<4, inner>, wide_quote>() == invalid_size);
  CHECK(write.operator()<slot_frame<3, inner>, wide_quote>() == invalid_size);
}

TEST_CASE("writer fills the slots of a list")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::list<number, 0, 4, size::dynamic<1, u8>, split::fixed<2>>>>;
  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<1>(std::array{1, 258})); }) == byte_vector{4, 0, 1, 1, 2});

  using texts = polyglot::list<text<size::to_region_end>, 0, 4, size::terminated<'\n'>, split::fixed<3>>;
  CHECK(write_bytes<polyglot::frame<polyglot::field<1, texts>>>([](auto& data) { return data.fill(set<1>([](polyglot::list_builder<texts>& list) { list.append("a"); list.append("bcd"); })); }) == byte_vector{'a', 0, 0, 'b', 'c', 'd', '\n'});
}

TEST_CASE("writer gives a sole element the size of its list")
{
  using sole = polyglot::list<number, 0, 1, size::to_region_end, split::implicit>;
  CHECK(write_slot<slot_frame<2, sole>>([](auto& list) { list.append(258); }) == byte_vector{1, 2});
  CHECK(write_slot<slot_frame<2, sole>>(std::array{258}) == byte_vector{1, 2});
  CHECK(write_slot<slot_frame<2, sole>>([](auto&) {}) == invalid_size);

  // The list states its size itself, so its builder has the plain type.
  using fixed = polyglot::list<number, 0, 1, size::fixed<2>, split::implicit>;
  CHECK(write_bytes<polyglot::frame<polyglot::field<1, fixed>>>([](auto& data) { return data.fill(set<1>([](polyglot::list_builder<fixed>& list) { list.append(258); })); }) == byte_vector{1, 2});
}

TEST_CASE("writer fills a slot behind the escapes of its text")
{
  using texts = polyglot::list<text<size::to_region_end>, 0, 4, size::quoted<double_quote>, split::fixed<4>>;
  using frame = polyglot::frame<polyglot::field<1, texts>>;
  auto write = [](std::string_view value) { return write_bytes<frame>([&](auto& data) { return data.fill(set<1, double_quote>(std::array{value})); }); };

  CHECK(write("a\"") == byte_vector{'"', 'a', '\\', '"', 0, '"'});
  CHECK(write("ab\"") == byte_vector{'"', 'a', 'b', '\\', '"', '"'});
  CHECK(write("abc\"") == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}
