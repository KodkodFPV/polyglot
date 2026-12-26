#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <string_view>
#include <expected>
#include <string>

namespace match = polyglot::match;
namespace size = polyglot::size;
namespace split = polyglot::split;

using namespace std::string_literals;
using namespace std::string_view_literals;
using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

namespace
{
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;

  using rest = polyglot::bytes<size::to_region_end>;
  using record = polyglot::bytes<size::fixed<3>>;
  using prefixed = polyglot::bytes<size::dynamic<1, u8>>;
  using quoted = polyglot::bytes<size::quoted<double_quote>>;
  using quotable = polyglot::bytes<size::quotable<double_quote>>;

  template<std::size_t N>
  using fixed = polyglot::bytes<size::fixed<N>>;

  template<typename Element>
  using single = polyglot::frame<polyglot::field<1, Element>>;

  template<typename Element, typename Policy, std::size_t MinNum = 0>
  using items = polyglot::list<Element, MinNum, 4, Policy, split::implicit>;

  template<typename Policy, typename First, typename Second>
  using pair = polyglot::tuple<Policy, split::implicit, polyglot::field<1, First>, polyglot::field<2, Second>>;

  template<typename Frame>
  Frame make_frame()
  {
    return []<typename... Fields>(std::type_identity<polyglot::frame<Fields...>>) { return polyglot::frame<Fields...>{Fields{}...}; }(std::type_identity<Frame>{});
  }

  // Writes an element as text, and closes every position of a container with a bar.
  std::string describe(const auto& data)
  {
    if constexpr (requires { data.size(); })
    {
      std::string result;
      for (std::size_t index = 0; index < data.size(); ++index)
        result += describe(data[index]) + '|';

      return result;
    }
    else if constexpr (requires { data.template get<1>(); })
      return describe(data.template get<1>()) + '|' + describe(data.template get<2>()) + '|';
    else
    {
      REQUIRE(data.has_value());

      return std::string{ascii_text(*data)};
    }
  }

  // Parses every prefix of a frame, which must wait, and then the whole frame. Returns the description of its first field.
  template<typename Frame>
  std::string parse(std::string_view input)
  {
    std::string result;
    std::size_t calls = 0;
    polyglot::parser parser{make_frame<Frame>(), [&](const auto& data)
    {
      ++calls;
      result = describe(data.template get<1>());
    }};

    for (std::size_t arrived = 0; arrived < input.size(); ++arrived)
    {
      INFO("arrived " << arrived);
      CHECK(parser.process(ascii_bytes(input.substr(0, arrived))) == std::unexpected(polyglot::err::id::frame_not_ready));
    }

    CHECK(calls == 0);
    CHECK(parser.process(ascii_bytes(input)) == input.size());
    CHECK(calls == 1);

    return result;
  }

  // Returns the result for a frame that must not be delivered.
  template<typename Frame>
  std::expected<std::size_t, polyglot::err::id> reject(std::string_view input)
  {
    polyglot::parser parser{make_frame<Frame>(), [](const auto&) { FAIL("an invalid frame was delivered"); }};

    return parser.process(ascii_bytes(input));
  }
}

TEST_CASE("parser ending ignores a terminator inside an element")
{
  using records = single<items<record, size::terminated<0>>>;
  CHECK(parse<records>("a\0bcde\0"sv) == "a\0b|cde|"s);
  CHECK(parse<records>("\0"sv).empty());

  using counted = single<items<prefixed, size::terminated<0>>>;
  CHECK(parse<counted>("\x02""a\0\x01""b\0"sv) == "a\0|b|"s);

  using slots = single<polyglot::list<rest, 0, 4, size::terminated<'\r', '\n'>, split::fixed<4>>>;
  CHECK(parse<slots>("a\r\nbcdef\r\n") == "a\r\nb|cdef|");

  using enclosed = single<items<quoted, size::terminated<'\n'>>>;
  CHECK(parse<enclosed>("\"a\nb\"\"\\\"\n\"\n") == "a\nb|\\\"\n|");
}

TEST_CASE("parser ending stops a list where its terminator stands")
{
  using records = single<items<record, size::terminated<0>>>;

  // A record that starts with the terminator cannot be told from the end.
  CHECK(parse<records>("\0"sv).empty());

  std::size_t calls = 0;
  polyglot::parser parser{make_frame<records>(), [&](const auto& data)
  {
    ++calls;
    CHECK(data.template get<1>().size() == 0);
  }};
  CHECK(parser.process(ascii_bytes("\0ab\0"sv)) == 1);
  CHECK(calls == 1);

  // The counts are checked at that end, and a list that is full must end.
  CHECK(reject<single<items<record, size::terminated<0>, 1>>>("\0"sv) == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(reject<records>("abcabcabcabcabc") == std::unexpected(polyglot::err::id::container_invalid_count));
}

TEST_CASE("parser ending tests a tuple only after its last member")
{
  using line = single<pair<size::terminated<'\n'>, fixed<2>, rest>>;
  CHECK(parse<line>("a\nbc\n") == "a\n|bc|");
  CHECK(parse<line>("\n\n\n") == "\n\n||");

  using bytes = single<pair<size::terminated<'\n'>, fixed<1>, fixed<1>>>;
  CHECK(parse<bytes>("\n\n\n") == "\n|\n|");
  CHECK(reject<bytes>("abc\n") == std::unexpected(polyglot::err::id::field_invalid_size));

  // One byte is enough to tell that the terminator does not stand there.
  CHECK(reject<bytes>("abc") == std::unexpected(polyglot::err::id::field_invalid_size));
}

TEST_CASE("parser ending reserves the members before a terminator")
{
  using line = single<pair<size::terminated<'\r', '\n'>, rest, fixed<2>>>;
  CHECK(parse<line>("abcd\r\n") == "ab|cd|");
  CHECK(parse<line>("ab\r\n") == "|ab|");
  CHECK(parse<line>("a\r\rb\r\n") == "a\r|\rb|");
  CHECK(reject<line>("a\r\n") == std::unexpected(polyglot::err::id::field_invalid_size));

  using enclosed = single<pair<size::terminated<'\n'>, quotable, fixed<2>>>;
  CHECK(parse<enclosed>("\"ab\"cd\n") == "ab|cd|");
  CHECK(parse<enclosed>("\"a\nb\"cd\n") == "a\nb|cd|");
  CHECK(parse<enclosed>("abcd\n") == "ab|cd|");
  CHECK(parse<enclosed>("\"\"\n\n\n") == "|\n\n|");
}

TEST_CASE("parser ending passes the sequences of outer containers")
{
  // The reserved bytes of both levels stand before the terminator.
  using inner = pair<size::to_region_end, rest, fixed<1>>;
  using outer = single<pair<size::terminated<'\n'>, inner, fixed<2>>>;
  CHECK(parse<outer>("abcde\n") == "ab|c||de|");
  CHECK(parse<outer>("abc\n") == "|a||bc|");
  CHECK(reject<outer>("ab\n") == std::unexpected(polyglot::err::id::field_invalid_size));

  using records = pair<size::to_region_end, fixed<1>, items<fixed<2>, size::to_region_end>>;
  CHECK(parse<single<pair<size::terminated<0>, records, fixed<1>>>>("a\0bcde\0"sv) == "a|\0b|cd|||e|"s);

  // A container with a known end passes nothing on.
  using known = pair<size::terminated<'\n'>, pair<size::fixed<3>, fixed<1>, rest>, rest>;
  CHECK(parse<single<known>>("a\nbc\n") == "a|\nb||c|");
}

TEST_CASE("parser ending stops a field at a marker")
{
  using records = polyglot::frame<polyglot::field<1, items<record, size::to_region_end>>, polyglot::stop<0>>;
  CHECK(parse<records>("a\0b\0"sv) == "a\0b|"s);
  CHECK(parse<records>("a\0bcde\0"sv) == "a\0b|cde|"s);

  // The fields before the marker are reserved.
  using reserved = polyglot::frame<polyglot::field<1, items<record, size::to_region_end>>, polyglot::field<2, fixed<2>>, polyglot::stop<'\n'>, polyglot::delimiter<'!'>>;
  CHECK(parse<reserved>("abc\nefgh\n!") == "abc|\nef|");
  CHECK(parse<reserved>("gh\n!").empty());

  using line = polyglot::frame<polyglot::field<1, quotable>, polyglot::stop<'\n'>>;
  CHECK(parse<line>("home\n") == "home");
  CHECK(parse<line>("\"home\"\n") == "home");
  CHECK(parse<line>("\"a\nb\"\n") == "a\nb");
  CHECK(parse<line>("a\"b\"\n") == "a\"b\"");
  CHECK(parse<line>("\n").empty());
  CHECK(reject<line>("\"a\"b\n") == std::unexpected(polyglot::err::id::field_invalid_stop));
  CHECK(reject<line>("\"ab\n") == std::unexpected(polyglot::err::id::frame_not_ready));

  // The enclosure of a container hides the marker as well.
  using group = polyglot::frame<polyglot::field<1, items<fixed<1>, size::quotable<double_quote>>>, polyglot::stop<'\n'>>;
  CHECK(parse<group>("\"a\nb\"\n") == "a|\n|b|");
  CHECK(parse<group>("ab\n") == "a|b|");
}

TEST_CASE("parser ending stops a field of a message at a marker")
{
  using message = polyglot::content<match::always, polyglot::field<1, items<record, size::to_region_end>>, polyglot::field<2, fixed<1>>>;
  using frame = polyglot::frame<polyglot::contents<message>, polyglot::field<3, fixed<1>>, polyglot::stop<0>>;

  CHECK(parse<frame>("a\0bcdefg\0"sv) == "a\0b|cde|"s);
}

TEST_CASE("parser ending reports bytes where a container must end")
{
  using frame = polyglot::frame<polyglot::field<1, pair<size::to_region_end, fixed<1>, fixed<1>>>, polyglot::stop<'\r', '\n'>>;

  CHECK(parse<frame>("ab\r\n") == "a|b|");
  CHECK(reject<frame>("abc\r\n") == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(reject<frame>("ab\rc\r\n") == std::unexpected(polyglot::err::id::field_invalid_size));
}

TEST_CASE("parser ending requires a terminator inside a known region")
{
  using line = pair<size::terminated<';'>, fixed<2>, rest>;
  using bounded = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, line>>;

  CHECK(parse<bounded>("\x03""ab;") == "ab||");
  CHECK(parse<bounded>("\x05""a;cd;") == "a;|cd|");
  CHECK(reject<bounded>("\x04""abcd") == std::unexpected(polyglot::err::id::field_invalid_terminator));
  CHECK(reject<bounded>("\x04""abc") == std::unexpected(polyglot::err::id::frame_not_ready));
  CHECK(reject<bounded>("\x03""abc") == std::unexpected(polyglot::err::id::field_invalid_terminator));

  // Neither a member nor the terminator may cross the end of the region.
  CHECK(reject<bounded>("\x01""a") == std::unexpected(polyglot::err::id::field_invalid_size));
  using wide = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, pair<size::terminated<'\r', '\n'>, rest, fixed<1>>>>;
  CHECK(parse<wide>("\x04""ab\r\n") == "a|b|");
  CHECK(reject<wide>("\x03""ab\r\n") == std::unexpected(polyglot::err::id::field_invalid_terminator));

  // A slot is complete, so the same holds inside it.
  using slots = single<polyglot::tuple<size::fixed<8>, split::fixed<4>, polyglot::field<1, line>, polyglot::field<2, line>>>;
  CHECK(parse<slots>("abc;a;c;") == "ab|c||a;|c||");
  CHECK(reject<slots>("abc;abcd") == std::unexpected(polyglot::err::id::field_invalid_terminator));
}

TEST_CASE("parser ending reports an error before the end has arrived")
{
  using state = polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 'A'>>;

  CHECK(reject<single<items<state, size::terminated<'\n'>>>>("X") == std::unexpected(polyglot::err::id::field_invalid_enum));
  CHECK(reject<single<items<quoted, size::terminated<'\n'>>>>("a") == std::unexpected(polyglot::err::id::field_invalid_quote));

  // A container with a known end waits for its whole content.
  CHECK(reject<single<items<state, size::dynamic<1, u8>>>>("\x02X") == std::unexpected(polyglot::err::id::frame_not_ready));
  using bounded = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, items<state, size::to_region_end>>>;
  CHECK(reject<bounded>("\x02X") == std::unexpected(polyglot::err::id::frame_not_ready));
  CHECK(reject<bounded>("\x02XA") == std::unexpected(polyglot::err::id::field_invalid_enum));
}

TEST_CASE("parser ending waits for the bytes that decide")
{
  // After the first member, the terminator needs both of its bytes.
  using line = single<items<fixed<1>, size::terminated<'\r', '\n'>>>;
  CHECK(parse<line>("a\r\r\n") == "a|\r|");
  CHECK(parse<line>("\ra\r\n") == "\r|a|");
}
