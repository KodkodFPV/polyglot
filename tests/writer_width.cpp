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

  template<typename Policy>
  using number = polyglot::value<std::uint32_t, Policy, polyglot::codec::bin::integer_be<std::uint32_t>>;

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

TEST_CASE("writer fills a slot with an element of its size")
{
  CHECK(write_slot<slot_frame<4, text<size::fixed<4>>>>("ab") == byte_vector{'a', 'b', 0, 0});
  CHECK(write_slot<slot_frame<4, text<size::fixed<4>>>>("abcd") == byte_vector{'a', 'b', 'c', 'd'});
  CHECK(write_slot<slot_frame<4, text<size::fixed<4>>>>("abcde") == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(write_slot<slot_frame<4, decimal<size::fixed<4>>>>(42) == byte_vector{'4', '2', 0, 0});

  CHECK(write_slot<slot_frame<3, number<size::fixed<3>>>>(258) == byte_vector{0, 1, 2});
  CHECK(write_slot<slot_frame<1, number<size::fixed<1>>>>(258) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("writer rejects an element that does not fill its slot")
{
  // A prefix or a terminator tells the end, so the rest of the slot would not belong to the element.
  CHECK(write_slot<slot_frame<4, text<size::dynamic<1, u8>>>>("abc") == byte_vector{3, 'a', 'b', 'c'});
  CHECK(write_slot<slot_frame<4, text<size::dynamic<1, u8>>>>("ab") == invalid_size);
  CHECK(write_slot<slot_frame<4, text<size::terminated<';'>>>>("abc") == byte_vector{'a', 'b', 'c', ';'});
  CHECK(write_slot<slot_frame<4, text<size::terminated<';'>>>>("ab") == invalid_size);
  CHECK(write_slot<slot_frame<4, text<size::terminated<';'>>>>("abcd") == invalid_size);

  // A binary value always has the width of its type there.
  CHECK(write_slot<slot_frame<5, number<size::dynamic<1, u8>>>>(258) == byte_vector{4, 0, 0, 1, 2});
  CHECK(write_slot<slot_frame<4, number<size::dynamic<1, u8>>>>(258) == invalid_size);

  using quotable = text<size::quotable<double_quote, wide_quote>>;
  CHECK(write_slot<slot_frame<6, quotable>, double_quote>("abcd") == byte_vector{'"', 'a', 'b', 'c', 'd', '"'});
  CHECK(write_slot<slot_frame<6, quotable>, wide_quote>("ab") == byte_vector{'<', '<', 'a', 'b', '>', '>'});
  CHECK(write_slot<slot_frame<6, quotable>, double_quote>("ab") == invalid_size);
  CHECK(write_slot<slot_frame<6, quotable>>("abcdef") == byte_vector{'a', 'b', 'c', 'd', 'e', 'f'});
  CHECK(write_slot<slot_frame<6, quotable>>("ab") == invalid_size);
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

  // Several delimited positions share the size.
  using pair = polyglot::tuple<size::fixed<5>, split::delimited<','>, polyglot::field<1, decimal<size::to_region_end>>, polyglot::field<2, decimal<size::to_region_end>>>;
  using pair_frame = polyglot::frame<polyglot::field<0, pair>>;
  CHECK(write_text<pair_frame>([](auto& data) { return data.fill(set<0>(set<1>(12), set<2>(34))); }) == "12,34");
  CHECK(write_text<pair_frame>([](auto& data) { return data.fill(set<0>(set<1>(1), set<2>(34))); }) == invalid_size);
}

TEST_CASE("writer fills the slots of a list")
{
  using numbers = polyglot::list<number<size::fixed<2>>, 0, 4, size::dynamic<1, u8>, split::fixed<2>>;
  CHECK(write_bytes<polyglot::frame<polyglot::field<1, numbers>>>([](auto& data) { return data.fill(set<1>(std::array{1, 258})); }) == byte_vector{4, 0, 1, 1, 2});

  using texts = polyglot::list<text<size::fixed<3>>, 0, 4, size::terminated<'\n'>, split::fixed<3>>;
  CHECK(write_bytes<polyglot::frame<polyglot::field<1, texts>>>([](auto& data) { return data.fill(set<1>(std::array{"a", "bcd"})); }) == byte_vector{'a', 0, 0, 'b', 'c', 'd', '\n'});
}

TEST_CASE("writer fills a slot behind the escapes of its text")
{
  using texts = polyglot::list<text<size::fixed<4>>, 0, 4, size::quoted<double_quote>, split::fixed<4>>;
  using frame = polyglot::frame<polyglot::field<1, texts>>;
  auto write = [](std::string_view value) { return write_bytes<frame>([&](auto& data) { return data.fill(set<1, double_quote>(std::array{value})); }); };

  CHECK(write("a\"") == byte_vector{'"', 'a', '\\', '"', 0, '"'});
  CHECK(write("ab\"") == byte_vector{'"', 'a', 'b', '\\', '"', '"'});
  CHECK(write("abc\"") == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}
