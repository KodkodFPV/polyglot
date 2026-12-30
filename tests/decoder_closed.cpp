#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"
#include "described.hpp"

#include <cstdint>
#include <cstddef>
#include <string_view>
#include <expected>
#include <string>

namespace match = polyglot::match;
namespace size = polyglot::size;
namespace split = polyglot::split;

using namespace std::string_literals;
using namespace std::string_view_literals;
using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

// These tests are about containers that end behind their last element.
namespace
{
  using rest = polyglot::bytes<size::implicit>;
  using prefixed = polyglot::bytes<size::dynamic<1, u8>>;

  template<std::size_t N>
  using fixed = polyglot::bytes<size::fixed<N>>;

  template<typename First, typename Second, typename Policy = size::implicit>
  using pair = polyglot::tuple<Policy, split::implicit, polyglot::field<1, First>, polyglot::field<2, Second>>;

  // A type, and data with their own length.
  using option = pair<fixed<1>, prefixed>;

  template<typename Element, std::size_t N, typename Policy = size::implicit>
  using exactly = polyglot::list<Element, N, N, Policy, split::implicit>;

  // Two fields without anything between or behind them.
  template<typename First, typename Second>
  using both = polyglot::frame<polyglot::field<1, First>, polyglot::field<2, Second>>;
}

TEST_CASE("decoder closed reads records of different lengths")
{
  using options = polyglot::list<option, 0, 8, size::dynamic<1, u8>, split::implicit>;
  CHECK(parse_all<both<options, fixed<1>>>("\x07""A\x02""xyB\x01z!") == "A|xy||B|z||/!");
  CHECK(parse_all<both<options, fixed<1>>>("\0!"sv) == "/!");

  // The data may hold every byte, also that of a terminator.
  using terminated = polyglot::list<option, 0, 8, size::terminated<0>, split::implicit>;
  CHECK(parse_all<both<terminated, fixed<1>>>("A\x02\0yB\x01z\0!"sv) == "A|\0y||B|z||/!"s);

  // A record that crosses the end of the list is an error.
  CHECK(reject<both<options, fixed<1>>>("\x03""A\x02x") == std::unexpected(polyglot::err::id::field_invalid_size));
}

TEST_CASE("decoder closed ends a tuple behind its last member")
{
  CHECK(parse_all<both<pair<fixed<1>, fixed<2>>, fixed<1>>>("abcd") == "a|bc|/d");
  CHECK(parse_all<both<option, prefixed>>("A\x01x\x02yz") == "A|x|/yz");
  CHECK(parse_all<both<pair<option, option>, fixed<1>>>("A\x01xB\0!"sv) == "A|x||B|||/!");

  // The bytes behind it belong to the next field, whatever they are.
  using line = polyglot::frame<polyglot::field<1, pair<fixed<1>, fixed<1>>>, polyglot::stop<'\r', '\n'>>;
  CHECK(parse_all<line>("ab\r\n") == "a|b|");
  CHECK(reject<line>("abc\r\n") == std::unexpected(polyglot::err::id::field_invalid_stop));

  using terminated = polyglot::frame<polyglot::field<1, pair<fixed<1>, fixed<1>, size::terminated<'\n'>>>>;
  CHECK(parse_all<terminated>("ab\n") == "a|b|");
  CHECK(reject<terminated>("abc\n") == std::unexpected(polyglot::err::id::field_invalid_terminator));

  // A length states another size than the tuple has.
  using bounded = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, option>>;
  CHECK(parse_all<bounded>("\x03""A\x01x") == "A|x|");
  CHECK(reject<bounded>("\x04""A\x01xy") == std::unexpected(polyglot::err::id::field_invalid_length));
}

TEST_CASE("decoder closed ends a list with a fixed count behind its last element")
{
  CHECK(parse_all<both<exactly<fixed<2>, 2>, fixed<1>>>("abcde") == "ab|cd|/e");
  CHECK(parse_all<both<exactly<prefixed, 2>, fixed<1>>>("\x01""a\0!"sv) == "a||/!");
  CHECK(parse_all<both<exactly<exactly<fixed<1>, 2>, 2>, fixed<1>>>("abcde") == "a|b||c|d||/e");

  // The marker is not looked for between the elements.
  using marked = polyglot::frame<polyglot::field<1, exactly<fixed<1>, 2>>, polyglot::stop<0>>;
  CHECK(parse_all<marked>("\0\x01\0"sv) == "\0|\x01|"s);

  // A list with its own size still states how many elements are missing.
  using sized = polyglot::frame<polyglot::field<1, exactly<fixed<2>, 2, size::dynamic<1, u8>>>>;
  CHECK(parse_all<sized>("\x04""abcd") == "ab|cd|");
  CHECK(reject<sized>("\x02""ab") == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("decoder closed counts a container as a field of a known width")
{
  using line = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, rest>, polyglot::field<2, pair<fixed<1>, fixed<1>>>>;
  CHECK(parse_all<polyglot::frame<polyglot::field<1, line>>>("\x04""abcd") == "ab|c|d||");
  CHECK(reject<polyglot::frame<polyglot::field<1, line>>>("\x01""a") == std::unexpected(polyglot::err::id::field_invalid_size));

  using marked = polyglot::frame<polyglot::field<1, rest>, polyglot::field<2, exactly<fixed<1>, 2>>, polyglot::stop<'\n'>>;
  CHECK(parse_all<marked>("abcd\n") == "ab/c|d|");
}

TEST_CASE("decoder closed ends a message behind its last field")
{
  using message = polyglot::content<match::always, polyglot::field<1, option>>;
  using frame = polyglot::frame<polyglot::contents<message>, polyglot::field<2, prefixed>>;
  CHECK(parse_all<frame>("A\x01x\x01y") == "A|x|/y");
}

TEST_CASE("decoder closed uses a known content completely")
{
  using content = polyglot::frame<polyglot::field<1, polyglot::tuple<size::fixed<2>, split::implicit, polyglot::field<1, option>>>>;
  CHECK(parse_all<content>("A\0"sv) == "A|||");

  using single = polyglot::frame<polyglot::field<1, polyglot::list<prefixed, 1, 1, size::fixed<2>, split::implicit>>>;
  CHECK(parse_all<single>("\x01""a") == "a|");

  using pairs = polyglot::frame<polyglot::field<1, pair<prefixed, fixed<1>, size::fixed<3>>>>;
  CHECK(parse_all<pairs>("\x01""ab") == "a|b|");
  CHECK(reject<pairs>("\0ab"sv) == std::unexpected(polyglot::err::id::field_invalid_size));
}

TEST_CASE("decoder closed reads open members of a fixed size between separators")
{
  using time = polyglot::tuple<size::fixed<8>, split::delimited<':'>, polyglot::field<1, rest>, polyglot::field<2, rest>, polyglot::field<3, rest>>;
  using line = polyglot::frame<polyglot::field<1, time>, polyglot::field<2, rest>, polyglot::stop<'\n'>>;
  CHECK(parse_all<line>("12:34:56 ok\n") == "12|34|56|/ ok");
}

TEST_CASE("decoder closed needs a separator for an open element")
{
  using items = polyglot::frame<polyglot::field<1, polyglot::list<rest, 0, 1, size::dynamic<1, u8>, split::delimited<','>>>>;
  CHECK(parse_all<items>("\x02""ab") == "ab|");
  CHECK(parse_all<items>("\0"sv).empty());
}
