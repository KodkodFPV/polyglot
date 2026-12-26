#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <array>
#include <string_view>
#include <span>
#include <expected>
#include <string>

namespace match = polyglot::match;
namespace size = polyglot::size;
namespace split = polyglot::split;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

namespace
{
  template<auto... Bytes>
  using sequence = size::sequence<Bytes...>;

  using double_quote = size::quote<sequence<'"'>, sequence<'"'>, sequence<'\\'>>;
  using single_quote = size::quote<sequence<'\''>, sequence<'\''>, sequence<'\\'>>;
  using doubled_quote = size::quote<sequence<'"'>, sequence<'"'>, sequence<'"'>>;
  using hash = size::quote<sequence<'#'>, sequence<'#'>>;
  using double_hash = size::quote<sequence<'#', '#'>, sequence<'#', '#'>, sequence<'\\'>>;
  using brackets = size::quote<sequence<'['>, sequence<']'>, sequence<'\\'>>;

  template<typename Policy>
  using text = polyglot::value<std::string_view, Policy, polyglot::codec::ascii::text>;

  using name = text<size::quoted<double_quote>>;
  using rest = polyglot::bytes<size::to_region_end>;

  template<typename Element>
  using line_of = polyglot::frame<polyglot::field<1, Element>, polyglot::stop<'\n'>>;

  template<typename Frame>
  Frame make_frame()
  {
    return []<typename... Fields>(std::type_identity<polyglot::frame<Fields...>>) { return polyglot::frame<Fields...>{Fields{}...}; }(std::type_identity<Frame>{});
  }

  std::string to_string(const auto& value)
  {
    REQUIRE(value.has_value());

    return std::string{ascii_text(*value)};
  }

  // Parses one enclosed field that a newline follows, and returns its interior.
  template<typename... Quotes>
  std::string read_interior(std::string_view content)
  {
    using frame = line_of<polyglot::bytes<size::quoted<Quotes...>>>;

    std::string result;
    polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data) { result = to_string(data.template get<1>()); }};

    const auto input = std::string{content} + '\n';
    CHECK(parser.process(ascii_bytes(input)) == input.size());

    return result;
  }

  // Every proper prefix of a frame must wait, and the whole frame must be delivered once.
  template<typename Frame>
  void check_splits(std::string_view input)
  {
    std::size_t calls = 0;
    polyglot::parser parser{make_frame<Frame>(), [&](const polyglot::frame_data<Frame>&) { ++calls; }};

    for (std::size_t arrived = 0; arrived < input.size(); ++arrived)
    {
      INFO("arrived " << arrived);
      CHECK(parser.process(ascii_bytes(input.substr(0, arrived))) == std::unexpected(polyglot::err::id::frame_not_ready));
    }

    CHECK(calls == 0);
    CHECK(parser.process(ascii_bytes(input)) == input.size());
    CHECK(calls == 1);
  }

  // Returns the result for a frame that must not be delivered.
  template<typename Frame>
  std::expected<std::size_t, polyglot::err::id> reject(std::string_view input)
  {
    polyglot::parser parser{make_frame<Frame>(), [](const polyglot::frame_data<Frame>&) { FAIL("an invalid frame was delivered"); }};

    return parser.process(ascii_bytes(input));
  }
}

TEST_CASE("parser enclosure delivers a quoted field of a frame")
{
  using frame = line_of<name>;

  std::string result;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data)
  {
    std::array<char, 16> buffer{};
    result = data.get<1>(buffer).value();
  }};

  CHECK(parser.process(ascii_bytes("\"my home\"\n")) == 10);
  CHECK(result == "my home");

  // The interior is only content, also where it looks like the stop.
  CHECK(parser.process(ascii_bytes("\"a\nb\"\n")) == 6);
  CHECK(result == "a\nb");

  // The escapes disappear with the copy.
  CHECK(parser.process(ascii_bytes("\"a\\\"b\\\\\"\n")) == 9);
  CHECK(result == "a\"b\\");
}

TEST_CASE("parser enclosure requires the markers of a quoted field")
{
  CHECK(reject<line_of<name>>("my home\n") == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(reject<line_of<name>>("'my home'\n") == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(reject<line_of<name>>("\"my\" home\n") == std::unexpected(polyglot::err::id::field_invalid_stop));
}

TEST_CASE("parser enclosure passes the whole interior to the element")
{
  CHECK(read_interior<double_quote>("\"\"").empty());
  CHECK(read_interior<double_quote>("\"a\\\"b\"") == "a\\\"b");

  using number = polyglot::value<std::uint8_t, size::quoted<double_quote>, u8>;
  CHECK(reject<line_of<number>>("\"ab\"\n") == std::unexpected(polyglot::err::id::codec_invalid_size));
  CHECK(reject<line_of<number>>("\"\"\n") == std::unexpected(polyglot::err::id::codec_invalid_size));

  using state = polyglot::enumeration<int, size::quoted<double_quote>, polyglot::case_str<1, "ON">, polyglot::case_str<2, "OFF">>;
  CHECK(reject<line_of<state>>("\"O\"\n") == std::unexpected(polyglot::err::id::field_invalid_enum));

  int result = 0;
  polyglot::parser parser{make_frame<line_of<state>>(), [&](const polyglot::frame_data<line_of<state>>& data) { result = data.get<1>().value(); }};
  CHECK(parser.process(ascii_bytes("\"OFF\"\n")) == 6);
  CHECK(result == 2);
}

TEST_CASE("parser enclosure opens with the longest marker")
{
  CHECK(read_interior<hash, double_hash>("##a#b##") == "a#b");
  CHECK(read_interior<double_hash, hash>("##a#b##") == "a#b");
  CHECK(read_interior<hash, double_hash>("#ab#") == "ab");
  CHECK(read_interior<double_quote, brackets>("[a\"b]") == "a\"b");
}

TEST_CASE("parser enclosure closes with its own unescaped marker")
{
  CHECK(read_interior<double_hash>("##a\\####") == "a\\##");
  CHECK(read_interior<double_quote>("\"a\\\\\"") == "a\\\\");
  CHECK(read_interior<double_quote>("\"a\\\\\\\"b\"") == "a\\\\\\\"b");
  CHECK(read_interior<doubled_quote>("\"a\"\"b\"") == "a\"\"b");
  CHECK(read_interior<double_quote, single_quote>("\"a',b\"") == "a',b");
  CHECK(read_interior<brackets>("[a[b\\]c]") == "a[b\\]c");

  // An escape before any other byte is content.
  CHECK(read_interior<double_quote>("\"a\\b\"") == "a\\b");
}

TEST_CASE("parser enclosure accepts binary markers")
{
  using binary = size::quote<sequence<0xAA, 0x55>, sequence<0xAA, 0x55>, sequence<0x7D, 0x7E>>;
  using frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::quoted<binary>>>, polyglot::stop<0>>;

  constexpr std::array<std::uint8_t, 12> input{0xAA, 0x55, 0x0D, 0x0A, 0x7D, 0x7E, 0xAA, 0x55, 0x01, 0xAA, 0x55, 0x00};

  std::span<const std::uint8_t> result;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data) { result = data.get<1>().value(); }};

  CHECK(parser.process(input) == input.size());
  CHECK(result.data() == input.data() + 2);
  CHECK(result.size() == 7);
}

TEST_CASE("parser enclosure starts the next implicit member after the closing marker")
{
  using pair = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<2, name>, polyglot::field<3, polyglot::bytes<size::quoted<brackets>>>>;
  using frame = polyglot::frame<polyglot::field<1, pair>>;

  std::string first;
  std::string second;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data)
  {
    std::array<char, 16> buffer{};
    first = data.get<1>().get<2>(buffer).value();
    second = to_string(data.get<1>().get<3>());
  }};

  CHECK(parser.process(ascii_bytes("\x08\"ab\"[cd]")) == 9);
  CHECK(first == "ab");
  CHECK(second == "cd");

  // The markers count towards the content, which the members must use up.
  CHECK(reject<frame>("\x09\"ab\"[cd]e") == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(reject<frame>("\x07\"ab\"[cd]") == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(reject<frame>("\x04\"ab\"") == std::unexpected(polyglot::err::id::field_invalid_quote));
}

TEST_CASE("parser enclosure separates the elements of an implicit list")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::list<polyglot::bytes<size::quoted<double_quote>>, 0, 3, size::dynamic<1, u8>, split::implicit>>>;

  std::string result;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data)
  {
    result.clear();
    for (std::size_t index = 0; index < data.get<1>().size(); ++index)
      result += to_string(data.get<1>()[index]) + ';';
  }};

  CHECK(parser.process(ascii_bytes("\x05\"abc\"")) == 6);
  CHECK(result == "abc;");

  CHECK(parser.process(ascii_bytes("\x09\"a\"\"\"\"bc\"")) == 10);
  CHECK(result == "a;;bc;");
}

TEST_CASE("parser enclosure fills a fixed slot")
{
  using slot = polyglot::tuple<size::to_region_end, split::fixed<5>, polyglot::field<2, text<size::quotable<double_quote>>>>;
  using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, slot>>;

  std::string result;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data)
  {
    std::array<char, 16> buffer{};
    result = data.get<1>().get<2>(buffer).value();
  }};

  CHECK(parser.process(ascii_bytes("\x05\"abc\"")) == 6);
  CHECK(result == "abc");
  CHECK(parser.process(ascii_bytes("\x05\"a\\\"\"")) == 6);
  CHECK(result == "a\"");

  // Without an enclosure, nothing is an escape. The quote of the earlier frame is gone.
  CHECK(parser.process(ascii_bytes("\x05""ab\\\\e")) == 6);
  CHECK(result == "ab\\\\e");

  CHECK(reject<frame>("\x05\"ab\"c") == std::unexpected(polyglot::err::id::field_invalid_size));
}

TEST_CASE("parser enclosure counts markers of different widths in a slot")
{
  using angles = size::quote<sequence<'<', '<'>, sequence<'>'>>;
  using frame = polyglot::frame<polyglot::field<1, polyglot::tuple<size::fixed<6>, split::fixed<6>, polyglot::field<2, polyglot::bytes<size::quoted<angles>>>>>>;

  std::string result;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data) { result = to_string(data.get<1>().get<2>()); }};

  CHECK(parser.process(ascii_bytes("<<abc>")) == 6);
  CHECK(result == "abc");
}

TEST_CASE("parser enclosure cannot leave its slot")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::tuple<size::fixed<8>, split::fixed<4>, polyglot::field<2, name>, polyglot::field<3, name>>>>;

  CHECK(reject<frame>("\"abcdef\"") == std::unexpected(polyglot::err::id::field_invalid_quote));
}

TEST_CASE("parser enclosure surrounds the whole content of a container")
{
  using items = polyglot::list<text<size::to_region_end>, 0, 4, size::quoted<double_quote>, split::delimited<','>>;
  using frame = line_of<items>;

  std::string result;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data)
  {
    result.clear();
    for (std::size_t index = 0; index < data.get<1>().size(); ++index)
    {
      std::array<char, 16> buffer{};
      result += data.get<1>().get(index, buffer).value();
      result += ';';
    }
  }};

  CHECK(parser.process(ascii_bytes("\"1,2,3\"\n")) == 8);
  CHECK(result == "1;2;3;");

  // The escapes of the enclosure reach into its elements.
  CHECK(parser.process(ascii_bytes("\"a\\\"b,c\"\n")) == 9);
  CHECK(result == "a\"b;c;");

  CHECK(parser.process(ascii_bytes("\"\"\n")) == 3);
  CHECK(result.empty());

  CHECK(reject<frame>("1,2,3\n") == std::unexpected(polyglot::err::id::field_invalid_quote));
}

TEST_CASE("parser enclosure prefers the inner quote of a text")
{
  using pair = polyglot::tuple<size::quoted<double_quote>, split::implicit, polyglot::field<2, text<size::quoted<single_quote>>>, polyglot::field<3, text<size::to_region_end>>>;
  using frame = line_of<pair>;

  std::string first;
  std::string second;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data)
  {
    std::array<char, 16> buffer{};
    first = data.get<1>().get<2>(buffer).value();
    second = data.get<1>().get<3>(buffer).value();
  }};

  CHECK(parser.process(ascii_bytes("\"'a\\'\\\"'b\\'\\\"\"\n")) == 15);
  CHECK(first == "a'\\\"");
  CHECK(second == "b\\'\"");
}

TEST_CASE("parser enclosure ends a field of a message")
{
  using command = polyglot::field<1, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
  using message = polyglot::content<match::equals<1, 'N'>, polyglot::field<2, polyglot::bytes<size::quoted<double_quote>>>, polyglot::field<3, rest>>;
  using frame = polyglot::frame<command, polyglot::contents<message>, polyglot::stop<'\n'>>;

  std::string first;
  std::string second;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame, message>& data)
  {
    first = to_string(data.get<2>());
    second = to_string(data.get<3>());
  }};

  CHECK(parser.process(ascii_bytes("N\"a\nb\"cd\n")) == 9);
  CHECK(first == "a\nb");
  CHECK(second == "cd");
}

TEST_CASE("parser enclosure stays inside the declared length")
{
  using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, polyglot::bytes<size::quotable<double_quote>>>, polyglot::stop<'!'>>;

  std::string result;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data) { result = to_string(data.get<1>()); }};

  CHECK(parser.process(ascii_bytes("\x04\"ab\"!")) == 6);
  CHECK(result == "ab");
  CHECK(parser.process(ascii_bytes("\x04""a\"b\"!")) == 6);
  CHECK(result == "a\"b\"");
  CHECK(parser.process(ascii_bytes({"\0!", 2})) == 2);
  CHECK(result.empty());

  CHECK(reject<frame>("\x03\"ab\"!") == std::unexpected(polyglot::err::id::field_invalid_quote));
}

TEST_CASE("parser enclosure reserves the members after a quotable one")
{
  using pair = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<2, polyglot::bytes<size::quotable<double_quote>>>, polyglot::field<3, polyglot::bytes<size::fixed<2>>>>;
  using frame = polyglot::frame<polyglot::field<1, pair>>;

  std::string first;
  std::string second;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data)
  {
    first = to_string(data.get<1>().get<2>());
    second = to_string(data.get<1>().get<3>());
  }};

  CHECK(parser.process(ascii_bytes("\x06\"ab\"cd")) == 7);
  CHECK(first == "ab");
  CHECK(second == "cd");

  CHECK(parser.process(ascii_bytes("\x04""abcd")) == 5);
  CHECK(first == "ab");
  CHECK(second == "cd");
}

TEST_CASE("parser enclosure waits for the markers of a quoted field")
{
  // Nothing follows the field, so it is complete with its closing marker.
  using single = polyglot::frame<polyglot::field<1, name>>;
  check_splits<single>("\"a\"");
  check_splits<single>("\"\"");
  check_splits<single>("\"a\\\"\\\\\"");

  using pair = polyglot::tuple<size::quoted<brackets>, split::implicit, polyglot::field<2, name>, polyglot::field<3, name>>;
  check_splits<line_of<pair>>("[\"a\\]b\"\"\"]\n");

  using binary = size::quote<sequence<'<', '<', '<'>, sequence<'>', '>'>, sequence<'\\', '-'>>;
  using wide = polyglot::frame<polyglot::field<1, polyglot::bytes<size::quoted<binary>>>>;
  check_splits<wide>("<<<a>b\\>c\\->>\\-\\->>");
}

TEST_CASE("parser enclosure waits for a longer opening marker")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::quoted<hash, double_hash>>>>;

  check_splits<frame>("##a##");
  check_splits<frame>("#a#");

  // As soon as no marker can open the enclosure, the field is wrong.
  using angles = size::quote<sequence<'<', '<'>, sequence<'>'>>;
  using wide = polyglot::frame<polyglot::field<1, polyglot::bytes<size::quoted<angles>>>>;
  CHECK(reject<wide>("<") == std::unexpected(polyglot::err::id::frame_not_ready));
  CHECK(reject<wide>("<a") == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(reject<wide>("a") == std::unexpected(polyglot::err::id::field_invalid_quote));
}

TEST_CASE("parser enclosure waits for the byte after a marker that may be an escape")
{
  check_splits<line_of<polyglot::bytes<size::quoted<doubled_quote>>>>("\"a\"\"b\"\n");
  check_splits<line_of<polyglot::bytes<size::quoted<doubled_quote>>>>("\"\"\"\"\n");

  // Without a byte after it, the marker cannot be told from an escape.
  CHECK(reject<polyglot::frame<polyglot::field<1, polyglot::bytes<size::quoted<doubled_quote>>>>>("\"a\"") == std::unexpected(polyglot::err::id::frame_not_ready));

  // The end of a complete region decides as well.
  using bounded = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, polyglot::bytes<size::quoted<doubled_quote>>>>;
  check_splits<bounded>("\x03\"a\"");
}

TEST_CASE("parser enclosure reports a region without room for its markers at once")
{
  using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, polyglot::bytes<size::quoted<double_quote, double_hash>>>>;

  // The opening marker needs one more byte than the region has.
  CHECK(reject<frame>("\x01#") == std::unexpected(polyglot::err::id::field_invalid_quote));

  // The first two bytes leave no room for a closing marker of the same width.
  CHECK(reject<frame>("\x03##") == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(reject<frame>("\x03\"a") == std::unexpected(polyglot::err::id::frame_not_ready));
  CHECK(reject<frame>("\x03\"ab") == std::unexpected(polyglot::err::id::field_invalid_quote));

  // An escaped marker that would cross the end is none, so the marker itself closes.
  using escaped = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, polyglot::bytes<size::quoted<doubled_quote>>>, polyglot::stop<'"'>>;
  check_splits<escaped>("\x03\"a\"\"");
}

TEST_CASE("parser enclosure waits for the whole region of a plain quotable field")
{
  using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, polyglot::bytes<size::quotable<double_quote, double_hash>>>>;

  check_splits<frame>("\x03""abc");
  check_splits<frame>("\x03#ab");
  check_splits<frame>("\x03\"a\"");
  check_splits<frame>("\x01#");
}

TEST_CASE("parser enclosure reads a row with quoted and quotable members")
{
  using code = polyglot::value<std::uint16_t, size::quotable<double_quote>, polyglot::codec::ascii::decimal<std::uint16_t>>;
  using plain_code = polyglot::value<std::uint16_t, size::to_region_end, polyglot::codec::ascii::decimal<std::uint16_t>>;

  std::string title;
  int number = 0;
  auto read = [&]<typename First, typename Second>(std::type_identity<First>, std::type_identity<Second>, std::string_view input)
  {
    using row = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, polyglot::field<2, First>, polyglot::field<3, Second>>;
    using frame = polyglot::frame<polyglot::field<1, row>>;

    check_splits<frame>(input);

    polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data)
    {
      std::array<char, 16> buffer{};
      title = data.template get<1>().template get<2>(buffer).value();
      number = data.template get<1>().template get<3>().value();
    }};
    CHECK(parser.process(ascii_bytes(input)) == input.size());
  };

  constexpr std::type_identity<name> required;
  constexpr std::type_identity<text<size::quotable<double_quote>>> optional;

  read(required, std::type_identity<code>{}, "\"my home\",42\n");
  CHECK(title == "my home");
  CHECK(number == 42);

  read(required, std::type_identity<code>{}, "\"my home\",\"43\"\n");
  CHECK(title == "my home");
  CHECK(number == 43);

  read(required, std::type_identity<plain_code>{}, "\"a,b\",44\n");
  CHECK(title == "a,b");
  CHECK(number == 44);

  read(optional, std::type_identity<code>{}, "home,45\n");
  CHECK(title == "home");
  CHECK(number == 45);

  read(optional, std::type_identity<code>{}, "\"a,b\",\"46\"\n");
  CHECK(title == "a,b");
  CHECK(number == 46);
}

TEST_CASE("parser enclosure reads a list of pairs with quotable values")
{
  using pair = polyglot::tuple<size::to_region_end, split::delimited<'='>, polyglot::field<2, text<size::to_region_end>>, polyglot::field<3, text<size::quotable<double_quote>>>>;
  using frame = polyglot::frame<polyglot::field<1, polyglot::list<pair, 0, 8, size::terminated<'\n'>, split::delimited<';'>>>>;

  constexpr std::string_view input = "a=\"x;y\";b=1\n";
  check_splits<frame>(input);

  std::string result;
  polyglot::parser parser{make_frame<frame>(), [&](const polyglot::frame_data<frame>& data)
  {
    const auto pairs = data.get<1>();
    for (std::size_t index = 0; index < pairs.size(); ++index)
    {
      std::array<char, 16> buffer{};
      result += pairs[index].get<2>(buffer).value();
      result += ':';
      result += pairs[index].get<3>(buffer).value();
      result += '|';
    }
  }};
  CHECK(parser.process(ascii_bytes(input)) == input.size());
  CHECK(result == "a:x;y|b:1|");
}
