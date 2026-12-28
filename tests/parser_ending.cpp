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

  // Two reserved bytes, such as a checksum, stand before the marker.
  template<typename Element>
  using checked = polyglot::frame<polyglot::field<1, Element>, polyglot::field<2, fixed<2>>, polyglot::stop<'\n'>>;

  template<typename Element, typename Policy, std::size_t MinNum = 0>
  using items = polyglot::list<Element, MinNum, 4, Policy, split::implicit>;

  template<typename Policy, typename First, typename Second, typename Split = split::implicit>
  using pair = polyglot::tuple<Policy, Split, polyglot::field<1, First>, polyglot::field<2, Second>>;

  template<typename Element, typename Policy, auto... Separator>
  using separated = polyglot::list<Element, 0, 4, Policy, split::delimited<Separator...>>;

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
      // An omitted position is no empty one.
      return data.has_value() ? std::string{ascii_text(*data)} : "-";
    }
  }

  // Parses every prefix of a frame, which must wait, and then the whole frame. Returns the description of its first field.
  template<typename Frame>
  std::string parse(std::string_view input)
  {
    std::string result;
    std::size_t calls = 0;
    polyglot::parser parser{Frame{}, [&](const auto& data)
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
    polyglot::parser parser{Frame{}, [](const auto&) { FAIL("an invalid frame was delivered"); }};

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

  using slots = single<polyglot::list<fixed<4>, 0, 4, size::terminated<'\r', '\n'>, split::fixed<4>>>;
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
  polyglot::parser parser{records{}, [&](const auto& data)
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
  using known = pair<size::terminated<'\n'>, pair<size::fixed<3>, fixed<1>, fixed<2>>, rest>;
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
  using slot = pair<size::terminated<';'>, fixed<2>, fixed<1>>;
  using slots = single<polyglot::tuple<size::fixed<8>, split::fixed<4>, polyglot::field<1, slot>, polyglot::field<2, slot>>>;
  CHECK(parse<slots>("abc;a;c;") == "ab|c||a;|c||");
  CHECK(reject<slots>("abc;abcd") == std::unexpected(polyglot::err::id::field_invalid_size));

  // Several delimited positions have no known width, so their elements may take the whole slot.
  using listed = single<polyglot::tuple<size::fixed<4>, split::fixed<4>, polyglot::field<1, polyglot::list<rest, 0, 4, size::terminated<';'>, split::delimited<','>>>>>;
  CHECK(reject<listed>("a,bc") == std::unexpected(polyglot::err::id::field_invalid_terminator));
}

TEST_CASE("parser ending reports a missing terminator before the errors of a value")
{
  using letter = polyglot::enumeration<int, size::terminated<';'>, polyglot::case_str<1, "A">>;
  using field = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, letter>>;
  CHECK(reject<field>("\x02""XY") == std::unexpected(polyglot::err::id::field_invalid_terminator));
  CHECK(reject<field>("\x02""X;") == std::unexpected(polyglot::err::id::field_invalid_enum));

  // A container is parsed first, because only its elements tell where its terminator is due.
  using letters = polyglot::list<polyglot::enumeration<int, size::fixed<1>, polyglot::case_str<1, "A">>, 0, 4, size::terminated<';'>, split::implicit>;
  using row = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, letters>>;
  CHECK(reject<row>("\x02""XY") == std::unexpected(polyglot::err::id::field_invalid_enum));
  CHECK(reject<row>("\x02""AA") == std::unexpected(polyglot::err::id::field_invalid_terminator));
  CHECK(reject<row>("\x02""X;") == std::unexpected(polyglot::err::id::field_invalid_enum));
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

  // The separator stands inside the terminator, which may start earlier.
  using row = single<pair<size::terminated<'a', 'b', 'c'>, rest, rest, split::delimited<'b'>>>;
  CHECK(parse<row>("xbyabc") == "x|y|");
  CHECK(parse<row>("xabyabc") == "xa|y|");
}

TEST_CASE("parser ending separates pairs around an enclosure")
{
  using entry = pair<size::to_region_end, rest, quotable, split::delimited<'='>>;
  using entries = single<separated<entry, size::terminated<'\n'>, ';'>>;

  CHECK(parse<entries>("a=\"x;y\";b=1\n") == "a|x;y||b|1||");
  CHECK(parse<entries>("a=\"x\ny=z\";=;b=\n") == "a|x\ny=z||-|-||b|-||");
  CHECK(parse<entries>("a=1;;b=2\n") == "a|1||-|-||b|2||");

  // The separator of the list ends the pair, which then has only one position.
  CHECK(reject<entries>("a;b=1\n") == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(reject<entries>("a=1=2\n") == std::unexpected(polyglot::err::id::container_invalid_count));
  CHECK(reject<entries>("a=\"x\"y;b=1\n") == std::unexpected(polyglot::err::id::field_invalid_separator));
}

TEST_CASE("parser ending keeps outer sequences inside a known end")
{
  using inner = separated<rest, size::dynamic<1, u8>, ';'>;
  using line = single<pair<size::terminated<'\n'>, inner, rest, split::delimited<','>>>;

  CHECK(parse<line>("\x05""a,b;c,d\n") == "a,b|c||d|");
  CHECK(parse<line>("\x03""\n;\n,d\n") == "\n|\n||d|");
  CHECK(reject<line>("\x01""ab,d\n") == std::unexpected(polyglot::err::id::field_invalid_separator));
}

TEST_CASE("parser ending requires the terminator of a delimited container")
{
  using inner = separated<rest, size::terminated<';'>, ','>;
  using slot = single<polyglot::list<inner, 0, 4, size::fixed<5>, split::fixed<5>>>;

  CHECK(parse<slot>("ab,c;") == "ab|c||");
  CHECK(reject<slot>("ab,cd") == std::unexpected(polyglot::err::id::field_invalid_terminator));
}

TEST_CASE("parser ending prefers the longer end over a separator")
{
  using line = single<separated<rest, size::terminated<'\r', '\n'>, '\r'>>;

  CHECK(parse<line>("a\r\n") == "a|");
  CHECK(parse<line>("a\rb\r\r\n") == "a|b|-|");
}

TEST_CASE("parser ending separates the elements before reserved bytes")
{
  // The byte before the stop looks like a separator, but the end of the list wins.
  using frame = polyglot::frame<polyglot::field<1, separated<rest, size::to_region_end, ','>>, polyglot::field<2, fixed<1>>, polyglot::stop<'\n'>>;
  CHECK(parse<frame>("a,bx\n") == "a|b|");
  CHECK(parse<frame>("a,b,\n") == "a|b|");
  CHECK(parse<frame>("a,,,\n") == "a|-|-|");
  CHECK(parse<frame>(",\n").empty());

  // The separator stands before the reserved member of its own element, the terminator behind the one of the row.
  using entry = pair<size::to_region_end, rest, fixed<1>>;
  using line = single<pair<size::terminated<'\n'>, separated<entry, size::to_region_end, ','>, fixed<2>>>;
  CHECK(parse<line>("abc,dexy\n") == "ab|c||d|e|||xy|");
  CHECK(parse<line>("abc,,de,y\n") == "ab|c||-|-||d|e|||,y|");

  // A separator that reaches into the reserved bytes is none.
  using arrows = single<pair<size::dynamic<1, u8>, separated<rest, size::to_region_end, '-', '>'>, fixed<1>>>;
  CHECK(parse<arrows>("\x04""ab->") == "ab-||>|");
  CHECK(parse<arrows>("\x05""a->b>") == "a|b||>|");
}

TEST_CASE("parser ending opens an enclosure before it looks for an end")
{
  // The marker starts with the separator and with the terminator, and still opens the enclosure.
  using hashes = size::quote<size::sequence<'#', '#'>, size::sequence<'!'>>;
  using hashed = polyglot::bytes<size::quotable<hashes>>;
  CHECK(parse<single<separated<hashed, size::terminated<'\n'>, '#'>>>("##a#b!#c\n") == "a#b|c|");
  CHECK(parse<single<items<polyglot::bytes<size::quoted<hashes>>, size::terminated<'#', '\n'>>>>("##a!##b!#\n") == "a|b|");
}

TEST_CASE("parser ending opens an enclosure before reserved bytes")
{
  // The end of the content is looked for behind the two reserved bytes, which is inside these enclosures.
  using line = checked<items<quoted, size::to_region_end>>;
  CHECK(parse<line>("\"a\nb\"XY\n") == "a\nb|");
  CHECK(parse<line>("\"a\"\"b\nc\"XY\n") == "a|b\nc|");
  CHECK(parse<line>("XY\n").empty());

  using slots = checked<polyglot::list<quotable, 0, 4, size::to_region_end, split::fixed<4>>>;
  CHECK(parse<slots>("\"a\n\"\"b\n\"XY\n") == "a\n|b\n|");

  using row = checked<separated<quoted, size::to_region_end, ','>>;
  CHECK(parse<row>("\"a\nb\"XY\n") == "a\nb|");
  CHECK(parse<row>("\"q\",\"\nb\"XY\n") == "q|\nb|");
  CHECK(parse<row>(",\"\nb\"XY\n") == "-|\nb|");
  CHECK(parse<row>("\"q\",,\"\nb\"XY\n") == "q|-|\nb|");
  CHECK(parse<row>("\"q\",X\n") == "q|");

  using columns = checked<pair<size::to_region_end, quoted, quotable, split::delimited<','>>>;
  CHECK(parse<columns>("\"a\nb\",cXY\n") == "a\nb|c|");
  CHECK(parse<columns>("\"a\",\"\nb\"XY\n") == "a|\nb|");
  CHECK(parse<columns>(",\"\nb\"XY\n") == "-|\nb|");
}

TEST_CASE("parser ending opens the enclosure of a first member")
{
  // A container without a prefix or marker of its own starts with the enclosure of its first member.
  using setting = pair<size::to_region_end, quoted, rest, split::delimited<'='>>;
  using settings = checked<separated<setting, size::to_region_end, ';'>>;
  CHECK(parse<settings>("\"a\nb\"=1;\"\nd\"=2XY\n") == "a\nb|1||\nd|2||");

  using names = checked<separated<items<quoted, size::to_region_end>, size::to_region_end, ';'>>;
  CHECK(parse<names>("\"a\nb\"\"c\";\"\nd\"XY\n") == "a\nb|c||\nd||");

  // A quotable container without its own enclosure starts like its first member as well.
  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>>;
  using group = pair<size::quotable<brackets>, quoted, rest, split::delimited<'='>>;
  using groups = checked<separated<group, size::to_region_end, ';'>>;
  CHECK(parse<groups>("\"a\nb\"=1;[\"\nd\"=2;]XY\n") == "a\nb|1||\nd|2;||");
}

TEST_CASE("parser ending finds an end behind reserved bytes whatever they mean")
{
  std::string result;
  const auto process = [&]<typename Frame>(std::type_identity<Frame>, std::string_view input)
  {
    polyglot::parser parser{Frame{}, [&](const auto& data) { result = describe(data.template get<1>()) + '/' + describe(data.template get<2>()); }};

    return parser.process(ascii_bytes(input));
  };

  using records = polyglot::frame<polyglot::field<1, items<record, size::to_region_end>>, polyglot::field<2, fixed<1>>, polyglot::stop<0>>;
  CHECK(process(std::type_identity<records>{}, "\x01\0\x02\x55\0"sv) == 2);
  CHECK(result == "/\x01");

  // The enclosure opens neither at the start nor behind a separator there, so it does not hide its bytes from the search.
  using row = polyglot::field<1, separated<quotable, size::to_region_end, ','>>;
  using searched = polyglot::frame<row, polyglot::field<2, fixed<4>>, polyglot::stop<'\n'>>;
  CHECK(process(std::type_identity<searched>{}, "a,\"x\ny\"1234\n") == 5);
  CHECK(result == "/a,\"x");

  using counted = polyglot::frame<polyglot::length<1, 2, 1, u8>, row, polyglot::field<2, fixed<4>>, polyglot::stop<'\n'>>;
  CHECK(process(std::type_identity<counted>{}, "\x0B""a,\"x\ny\"1234\n") == 13);
  CHECK(result == "a|x\ny|/1234");
}

TEST_CASE("parser ending keeps neighbouring doubled markers in one enclosure")
{
  using doubled = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'"'>>;
  using elements = polyglot::frame<polyglot::field<1, items<polyglot::bytes<size::quoted<doubled>>, size::to_region_end>>, polyglot::stop<'\n'>>;
  CHECK(parse<elements>("\"ab\"\"cd\"\n") == "ab\"\"cd|");
}

TEST_CASE("parser ending waits when its terminator starts an opening marker")
{
  // The byte behind the terminator tells whether it opens another enclosure.
  using marker = size::quote<size::sequence<'<', '<'>, size::sequence<'>'>>;
  using tags = single<items<polyglot::bytes<size::quoted<marker>>, size::terminated<'<'>>>;
  using rows = single<separated<polyglot::bytes<size::quoted<marker>>, size::terminated<'<'>, ','>>;

  std::string result;
  const auto process = [&]<typename Frame>(std::type_identity<Frame>, std::string_view input)
  {
    polyglot::parser parser{Frame{}, [&](const auto& data) { result = describe(data.template get<1>()); }};

    return parser.process(ascii_bytes(input));
  };

  CHECK(process(std::type_identity<tags>{}, "<<a><<b><") == std::unexpected(polyglot::err::id::frame_not_ready));
  CHECK(process(std::type_identity<tags>{}, "<<a><<b><X") == 9);
  CHECK(result == "a|b|");

  CHECK(process(std::type_identity<rows>{}, "<<a>,<<b><X") == 10);
  CHECK(result == "a|b|");
}

TEST_CASE("parser ending opens no enclosure behind the last element of a full list")
{
  // No element can follow, so the reserved bytes may look like the start of one.
  using line = polyglot::frame<polyglot::field<1, polyglot::list<quoted, 0, 2, size::to_region_end, split::implicit>>, polyglot::field<2, fixed<1>>, polyglot::stop<'\n'>>;
  CHECK(parse<line>("\"a\"\"b\"\"\n") == "a|b|");
  CHECK(parse<line>("\"a\"\"b\"x\n") == "a|b|");
  CHECK(reject<line>("\"a\"\"b\"\"c\"x\n") == std::unexpected(polyglot::err::id::container_invalid_count));

  using row = checked<polyglot::list<quoted, 0, 2, size::to_region_end, split::delimited<','>>>;
  CHECK(parse<row>("\"a\",\"b\",\"\n") == "a|b|");
  CHECK(parse<row>("\"a\",,\"\n") == "a|-|");
  CHECK(reject<row>("\"a\",\"b\",\"c\"xy\n") == std::unexpected(polyglot::err::id::container_invalid_count));

  // A list of one element never has a separator, so its terminator may be the same or start with it.
  using first = polyglot::frame<polyglot::field<1, polyglot::list<quoted, 0, 1, size::terminated<','>, split::delimited<','>>>, polyglot::field<2, quoted>>;
  CHECK(parse<first>("\"a\",\"b\"") == "a|");
  CHECK(parse<first>(",\"b\"").empty());

  using marked = single<polyglot::list<quoted, 0, 1, size::terminated<',', '"'>, split::delimited<','>>>;
  CHECK(parse<marked>("\"a\",\"") == "a|");
  CHECK(parse<marked>(",\"").empty());

  using tag = polyglot::bytes<size::quoted<size::quote<size::sequence<'<', '<'>, size::sequence<'>'>>>>;
  CHECK(parse<single<polyglot::list<tag, 0, 1, size::terminated<'<'>, split::implicit>>>("<<a><") == "a|");
}

TEST_CASE("parser ending hides separators and terminators inside an enclosure")
{
  using line = single<separated<quotable, size::terminated<'\n'>, ','>>;
  CHECK(parse<line>("\"a\nb\",c\n") == "a\nb|c|");
  CHECK(parse<line>("\"\",\n") == "|-|");
  CHECK(reject<line>("\"ab,c\n") == std::unexpected(polyglot::err::id::frame_not_ready));

  // An element without its enclosure is an error, an omitted one is not.
  using required = single<separated<quoted, size::terminated<'\n'>, ','>>;
  CHECK(parse<required>("\"a\",,\"b\"\n") == "a|-|b|");
  CHECK(reject<required>("a,\"b\"\n") == std::unexpected(polyglot::err::id::field_invalid_quote));
  CHECK(reject<required>("\"ab\"c,d\n") == std::unexpected(polyglot::err::id::field_invalid_separator));

  // The same separator inside the enclosure of a list, and enclosures at two levels.
  using single_quote = size::quote<size::sequence<'\''>, size::sequence<'\''>>;
  using inner = separated<polyglot::bytes<size::quotable<single_quote>>, size::quotable<double_quote>, ','>;
  using row = single<pair<size::terminated<'\n'>, inner, rest, split::delimited<','>>>;
  CHECK(parse<row>("\"1,2\n,3\",34\n") == "1|2\n|3||34|");
  CHECK(parse<row>("\"'a,b',c\",d\n") == "a,b|c||d|");
  CHECK(parse<row>("1,2\n") == "1||2|");
}

TEST_CASE("parser ending accepts the same terminator at two levels")
{
  using line = polyglot::bytes<size::terminated<0>>;
  CHECK(parse<single<items<line, size::terminated<0>>>>("A\0BC\0\0"sv) == "A|BC|");
  CHECK(parse<single<items<line, size::terminated<0>>>>("\0"sv).empty());

  // The terminator of an element may also contain the one of its container, or a marker of the frame.
  using wide = polyglot::bytes<size::terminated<'-', '\n'>>;
  CHECK(parse<single<items<wide, size::terminated<'\n'>>>>("a-\nb\nc-\n\n") == "a|b\nc|");
  CHECK(parse<polyglot::frame<polyglot::field<1, items<wide, size::to_region_end>>, polyglot::stop<'\n'>>>("a-\nb-\n\n") == "a|b|");

  using message = polyglot::content<match::always, polyglot::field<1, items<polyglot::bytes<size::terminated<0xBB, 0xAA, 0x00>>, size::to_region_end>>>;
  CHECK(parse<polyglot::frame<polyglot::contents<message>, polyglot::stop<0xAA, 0x00>>>("A\xBB\xAA\0\xAA\0"sv) == "A|");
}

TEST_CASE("parser ending accepts a separator that contains the terminator")
{
  using line = single<pair<size::terminated<'\n'>, rest, rest, split::delimited<'\r', '\n'>>>;
  CHECK(parse<line>("a\r\nb\n") == "a|b|");
  CHECK(reject<line>("a\nb\n") == std::unexpected(polyglot::err::id::container_invalid_count));

  // The stop behind the reserved byte does not stand in the first two bytes of the separator.
  using frame = polyglot::frame<polyglot::field<1, separated<rest, size::to_region_end, '-', '\r', '\n'>>, polyglot::field<2, fixed<1>>, polyglot::stop<'\n'>>;
  CHECK(parse<frame>("a-\r\nbx\n") == "a|b|");
}

TEST_CASE("parser ending accepts elements that end with the separator")
{
  using line = polyglot::bytes<size::terminated<';'>>;
  CHECK(parse<single<separated<line, size::terminated<'\n'>, ';'>>>("a;;b;\n") == "a|b|");
  CHECK(reject<single<separated<line, size::terminated<'\n'>, ';'>>>("a;b;\n") == std::unexpected(polyglot::err::id::field_invalid_separator));
}
