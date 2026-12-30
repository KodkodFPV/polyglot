#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <string_view>
#include <span>
#include <expected>
#include <string>

namespace size = polyglot::size;
namespace split = polyglot::split;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

namespace
{
  using rest = polyglot::bytes<size::implicit>;
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;
  using comma = split::delimited<','>;

  using cell = polyglot::bytes<size::quotable<double_quote>>;
  using items_type = polyglot::list<rest, 0, 8, size::quotable<double_quote>, comma>;
  using row_type = polyglot::tuple<size::terminated<'\n'>, comma, polyglot::field<1, cell>, polyglot::field<2, items_type>, polyglot::field<3, cell>>;
  using message = polyglot::frame<polyglot::start<'@'>, polyglot::field<10, row_type>>;

  template<typename Policy>
  using text_of = polyglot::value<std::string_view, Policy, polyglot::codec::ascii::text>;

  using plain_text = text_of<size::implicit>;
  using text = text_of<size::quotable<double_quote>>;

  template<typename Data, auto Id>
  concept has_get = requires(const Data& data) { data.template get<Id>(); };

  template<typename Data, auto Id>
  concept has_buffer_get = requires(const Data& data, std::span<char> output) { data.template get<Id>(output); };

  template<typename Data>
  concept has_index = requires(const Data& data) { data[0]; };

  template<typename Data>
  concept has_buffer_index = requires(const Data& data, std::span<char> output) { data.get(0, output); };

  // Parses a list that holds only this element, and returns its text.
  template<typename... Quotes>
  std::string read_element(std::string_view element)
  {
    using items_type = polyglot::list<text_of<size::quotable<Quotes...>>, 0, 1, size::terminated<'\n'>, comma>;
    using frame = polyglot::frame<polyglot::field<10, items_type>>;

    std::string result;
    polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
    {
      std::array<char, 32> buffer{};
      const auto value = data.template get<10>().get(0, buffer);
      REQUIRE(value.has_value());
      CHECK(value->data() == buffer.data());
      result = *value;
    }};

    const std::string input = std::string{element} + '\n';
    CHECK(decoder.process(ascii_bytes(input)) == input.size());

    return result;
  }
}

TEST_CASE("decoder quoted hides separators inside an enclosure")
{
  std::size_t calls = 0;
  polyglot::decoder decoder{message{}, [&](const polyglot::frame_data<message>& data)
  {
    ++calls;

    const auto row = data.get<10>();

    CHECK(ascii_text(*row.get<1>()).compare("12") == 0);
    CHECK(ascii_text(*row.get<3>()).compare("34") == 0);

    // The enclosure markers are removed, and the interior splits on its own separators.
    const auto items = row.get<2>();
    REQUIRE(items.size() == 3);
    CHECK(ascii_text(*items[0]).compare("1") == 0);
    CHECK(ascii_text(*items[1]).compare("2") == 0);
    CHECK(ascii_text(*items[2]).compare("3") == 0);
  }};

  CHECK(decoder.process(ascii_bytes("@12,\"1,2,3\",34\n")) == 15);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted hides separators inside an enumeration case")
{
  using name = polyglot::field<1, polyglot::enumeration<int, size::quotable<double_quote>, polyglot::case_str<1, "A">, polyglot::case_str<2, "A,B">>>;
  using row = polyglot::tuple<size::terminated<'\n'>, comma, name, polyglot::field<2, rest>>;
  using frame = polyglot::frame<polyglot::field<10, row>>;

  int expected = 0;
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(data.get<10>().get<1>() == expected);
  }};

  expected = 2;
  CHECK(decoder.process(ascii_bytes("\"A,B\",1\n")) == 8);

  // Without the enclosure, the position ends at the separator.
  expected = 1;
  CHECK(decoder.process(ascii_bytes("A,B\n")) == 4);
  CHECK(calls == 2);
}

TEST_CASE("decoder quoted reports an unclosed or misplaced enclosure")
{
  using row = polyglot::tuple<size::terminated<'\n'>, comma, polyglot::field<1, cell>, polyglot::field<2, cell>>;
  using frame = polyglot::frame<polyglot::field<10, row>>;

  polyglot::decoder decoder{frame{}, [](const auto&) { FAIL("an invalid enclosure must not deliver a frame"); }};

  // The enclosure hides the row terminator, so its closing marker may still arrive.
  CHECK(decoder.process(ascii_bytes("\"ab\n")) == std::unexpected(polyglot::err::id::frame_not_ready));
  // A closing marker must meet a separator or the container end.
  CHECK(decoder.process(ascii_bytes("\"ab\"c,d\n")) == std::unexpected(polyglot::err::id::field_invalid_separator));
}

TEST_CASE("decoder quoted selects the longest opening marker")
{
  using short_type = size::quote<size::sequence<'#'>, size::sequence<'#'>>;
  using long_type = size::quote<size::sequence<'#', '#'>, size::sequence<'#', '#'>>;
  using hashed = polyglot::bytes<size::quotable<short_type, long_type>>;
  using row = polyglot::tuple<size::terminated<'\n'>, comma, polyglot::field<1, hashed>, polyglot::field<2, hashed>>;
  using frame = polyglot::frame<polyglot::field<10, row>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(ascii_text(*data.get<10>().get<1>()).compare("a,b") == 0);
    CHECK(ascii_text(*data.get<10>().get<2>()).compare("c") == 0);
  }};

  CHECK(decoder.process(ascii_bytes("##a,b##,c\n")) == 10);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted recognizes multi-byte markers escapes and separators")
{
  using binary = size::quote<size::sequence<0xAA, 0x55>, size::sequence<0xAA, 0x55>, size::sequence<0x7D, 0x7E>>;
  using items_type = polyglot::list<polyglot::bytes<size::quotable<binary>>, 0, 4, size::dynamic<1, u8>, split::delimited<0x0D, 0x0A>>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  // Enclosed: separator, escaped marker, one byte. Then one plain and one omitted position.
  const std::array<std::uint8_t, 17> input{16, 0xAA, 0x55, 0x0D, 0x0A, 0x7D, 0x7E, 0xAA, 0x55, 0x01, 0xAA, 0x55, 0x0D, 0x0A, 0x02, 0x0D, 0x0A};
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    const auto items = data.get<10>();
    REQUIRE(items.size() == 3);
    REQUIRE(items[0].has_value());
    CHECK(std::ranges::equal(*items[0], std::span{input}.subspan(3, 7)));
    REQUIRE(items[1].has_value());
    CHECK(std::ranges::equal(*items[1], std::span{input}.subspan(14, 1)));
    CHECK_FALSE(items[2].has_value());
  }};
  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted escape consumes its complete marker")
{
  // The marker repeats one byte, so a partly consumed escape would leave a false closing marker.
  using repeated = size::quote<size::sequence<'#', '#'>, size::sequence<'#', '#'>, size::sequence<'\\'>>;
  using items_type = polyglot::list<polyglot::bytes<size::quotable<repeated>>, 0, 4, size::terminated<'\n'>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a\\##") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("##a\\####\n")) == 9);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted keeps an enclosed empty position present")
{
  using items_type = polyglot::list<cell, 0, 4, size::terminated<'\n'>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    const auto items = data.get<10>();
    REQUIRE(items.size() == 2);
    REQUIRE(items[0].has_value());
    CHECK(items[0]->empty());
    CHECK_FALSE(items[1].has_value());
  }};
  CHECK(decoder.process(ascii_bytes("\"\",\n")) == 4);
  CHECK(calls == 1);

  // Unlike an omitted position, a present one must satisfy its codec.
  using numbers_type = polyglot::frame<polyglot::field<10, polyglot::list<polyglot::value<std::uint8_t, size::quotable<double_quote>, u8>, 0, 4, size::terminated<'\n'>, comma>>>;
  polyglot::decoder numbers{numbers_type{}, [](const auto&) {}};
  CHECK(numbers.process(ascii_bytes("a,\n")) == 3);
  CHECK(numbers.process(ascii_bytes("a,\"\"\n")) == std::unexpected(polyglot::err::id::codec_invalid_size));
}

TEST_CASE("decoder quoted tells an enclosed empty text from an omitted one")
{
  using row = polyglot::list<text, 0, 4, size::terminated<'\n'>, comma>;
  using frame = polyglot::frame<polyglot::field<10, row>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    const auto items = data.get<10>();
    REQUIRE(items.size() == 3);

    std::array<char, 1> buffer{};
    const auto second = items.get(1, buffer);
    REQUIRE(second.has_value());
    CHECK(second->compare("a") == 0);

    // An empty text needs no room.
    const auto first = items.get(0, {});
    REQUIRE(first.has_value());
    CHECK(first->empty());
    CHECK(items.get(2, buffer) == std::unexpected(polyglot::err::id::field_omitted));
    CHECK(items.get(3, buffer) == std::unexpected(polyglot::err::id::field_omitted));
  }};

  CHECK(decoder.process(ascii_bytes("\"\",a,\n")) == 6);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted known contents bound their enclosures")
{
  using part = polyglot::tuple<size::fixed<4>, split::implicit, polyglot::field<1, polyglot::bytes<size::quoted<double_quote>>>>;
  using parts = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, part>, polyglot::field<2, part>>;
  using frame = polyglot::frame<polyglot::field<10, parts>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    CHECK(ascii_text(*data.get<10>().get<1>().get<1>()).compare("ab") == 0);
    CHECK(ascii_text(*data.get<10>().get<2>().get<1>()).compare("cd") == 0);
  }};

  CHECK(decoder.process(ascii_bytes("\x08\"ab\"\"cd\"")) == 9);
  CHECK(calls == 1);

  // The closing marker lies outside the first part.
  CHECK(decoder.process(ascii_bytes("\x08\"abcdef\"")) == std::unexpected(polyglot::err::id::field_invalid_quote));
  // The enclosure does not fill its part.
  CHECK(decoder.process(ascii_bytes("\x08\"a\"x\"cd\"")) == std::unexpected(polyglot::err::id::field_invalid_size));
  // The last part is incomplete.
  CHECK(decoder.process(ascii_bytes("\x07\"ab\"\"c\"")) == std::unexpected(polyglot::err::id::field_invalid_size));
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted treats a marker inside an unquoted element as content")
{
  using items_type = polyglot::list<cell, 0, 4, size::terminated<'\n'>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a\"b") == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare("c") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("a\"b,c\n")) == 6);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted accepts an escape equal to its marker")
{
  using doubled = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'"'>>;
  using items_type = polyglot::list<polyglot::bytes<size::quotable<doubled>>, 0, 4, size::terminated<'\n'>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a\"\"b") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("\"a\"\"b\"\n")) == 7);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted ignores other quotes inside an enclosure")
{
  using single_quote = size::quote<size::sequence<'\''>, size::sequence<'\''>>;
  using items_type = polyglot::list<polyglot::bytes<size::quotable<double_quote, single_quote>>, 0, 4, size::terminated<'\n'>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare("a',b") == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare("c") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("\"a',b\",c\n")) == 9);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted closes an enclosure after a doubled escape")
{
  using items_type = polyglot::list<cell, 0, 4, size::terminated<'\n'>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare(R"(a\\)") == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare("b") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("\"a\\\\\",b\n")) == 8);
  CHECK(calls == 1);

  // The third escape is not doubled, so it escapes the marker and nothing closes the enclosure yet.
  CHECK(decoder.process(ascii_bytes("\"a\\\\\\\",b\n")) == std::unexpected(polyglot::err::id::frame_not_ready));
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted reads a doubled escape before an escaped marker")
{
  using items_type = polyglot::list<cell, 0, 4, size::terminated<'\n'>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare(R"(a\\\"b)") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("\"a\\\\\\\"b\"\n")) == 9);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted consumes a complete doubled multi-byte escape")
{
  using binary = size::quote<size::sequence<0xAA, 0x55>, size::sequence<0xAA, 0x55>, size::sequence<0x7D, 0x7E>>;
  using items_type = polyglot::list<polyglot::bytes<size::quotable<binary>>, 0, 4, size::dynamic<1, u8>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  // The escape is doubled right before the closing marker.
  const std::array<std::uint8_t, 12> input{11, 0xAA, 0x55, 0x01, 0x7D, 0x7E, 0x7D, 0x7E, 0xAA, 0x55, ',', 0x02};
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    const auto items = data.get<10>();
    REQUIRE(items.size() == 2);
    REQUIRE(items[0].has_value());
    CHECK(std::ranges::equal(*items[0], std::span{input}.subspan(3, 5)));
    REQUIRE(items[1].has_value());
    CHECK(std::ranges::equal(*items[1], std::span{input}.subspan(11, 1)));
  }};
  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted closes an enclosure with its own closing marker")
{
  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>, size::sequence<'\\'>>;
  using items_type = polyglot::list<polyglot::bytes<size::quotable<brackets, double_quote>>, 0, 4, size::terminated<'\n'>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::string_view first;
  std::string_view second;
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0]).compare(first) == 0);
    CHECK(ascii_text(*data.get<10>()[1]).compare(second) == 0);
  }};

  first = "a,b";
  second = "c";
  CHECK(decoder.process(ascii_bytes("[a,b],c\n")) == 8);

  // Only the closing marker needs an escape. A nested opening marker is content, and the first closing marker ends the enclosure.
  first = R"(a[b\]c)";
  second = "d]";
  CHECK(decoder.process(ascii_bytes("[a[b\\]c],\"d]\"\n")) == 14);
  CHECK(calls == 2);

  CHECK(decoder.process(ascii_bytes("[a[,b\n")) == std::unexpected(polyglot::err::id::frame_not_ready));
  CHECK(decoder.process(ascii_bytes("[a[b]c],d\n")) == std::unexpected(polyglot::err::id::field_invalid_separator));
  CHECK(calls == 2);
}

TEST_CASE("decoder quoted removes markers of different widths")
{
  using uneven = size::quote<size::sequence<'<', '<'>, size::sequence<'>'>>;
  using part = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, polyglot::bytes<size::quotable<uneven>>>>;
  using parts = polyglot::list<part, 0, 2, size::terminated<'\n'>, split::implicit>;
  using frame = polyglot::frame<polyglot::field<10, parts>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 2);
    CHECK(ascii_text(*data.get<10>()[0].get<1>()).compare("abc") == 0);
    CHECK(ascii_text(*data.get<10>()[1].get<1>()).compare("<abcd>") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("\x06<<abc>\x06<abcd>\n")) == 15);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted counts markers in the size prefix")
{
  using items_type = polyglot::list<cell, 0, 4, size::dynamic<1, u8>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;
    REQUIRE(data.get<10>().size() == 1);
    CHECK(ascii_text(*data.get<10>()[0]).compare("abc") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("\x05\"abc\"")) == 6);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted delivers a text without markers and escapes")
{
  using doubled = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'"'>>;
  using hashes = size::quote<size::sequence<'#', '#'>, size::sequence<'#', '#'>, size::sequence<'\\'>>;
  using long_escape = size::quote<size::sequence<'#', '#'>, size::sequence<'#', '#'>, size::sequence<'<', '>'>>;
  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>, size::sequence<'\\'>>;
  using uneven = size::quote<size::sequence<'<', '<'>, size::sequence<'>'>>;

  CHECK(read_element<double_quote>(R"("my \"home\"")").compare(R"(my "home")") == 0);
  CHECK(read_element<double_quote>(R"("C:\\\"x\"\\")").compare(R"(C:\"x"\)") == 0);
  CHECK(read_element<doubled>(R"("a""b""""")").compare(R"(a"b"")") == 0);
  CHECK(read_element<hashes>(R"(##a\##b#c##)").compare("a##b#c") == 0);
  CHECK(read_element<long_escape>("##a<><>b<>##<c##").compare("a<>b##<c") == 0);
  CHECK(read_element<brackets>(R"([a[b\]c])").compare("a[b]c") == 0);
  CHECK(read_element<uneven>("<<abc>").compare("abc") == 0);

  // An escape before any other character stands for itself.
  CHECK(read_element<double_quote>(R"("a\n")").compare(R"(a\n)") == 0);
}

TEST_CASE("decoder quoted delivers a plain text as it is")
{
  CHECK(read_element<double_quote>("home").compare("home") == 0);
  CHECK(read_element<double_quote>(R"(a\\b\"c")").compare(R"(a\\b\"c")") == 0);
}

TEST_CASE("decoder quoted reads escapes by the quote that encloses the text")
{
  using single_quote = size::quote<size::sequence<'\''>, size::sequence<'\''>, size::sequence<'!'>>;

  CHECK(read_element<double_quote, single_quote>(R"("it's\" !'")").compare(R"(it's" !')") == 0);
  CHECK(read_element<double_quote, single_quote>(R"('it!'s\" !!')").compare(R"(it's\" !)") == 0);
}

TEST_CASE("decoder quoted delivers a text only when it fits")
{
  using items_type = polyglot::list<text, 0, 4, size::terminated<'\n'>, comma>;
  using frame = polyglot::frame<polyglot::field<10, items_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    // Neither the markers nor the escape take room.
    std::array<char, 3> exact{};
    const auto value = data.get<10>().get(0, exact);
    REQUIRE(value.has_value());
    CHECK(value->compare("a\"b") == 0);

    std::array<char, 2> narrow{};
    CHECK(data.get<10>().get(0, narrow) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  }};
  CHECK(decoder.process(ascii_bytes("\"a\\\"b\"\n")) == 7);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted removes the padding inside an enclosure")
{
  using part = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, text>>;
  using parts = polyglot::list<part, 0, 2, size::terminated<'\n'>, split::implicit>;
  using frame = polyglot::frame<polyglot::field<10, parts>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    std::array<char, 2> buffer{};
    const auto value = data.get<10>()[0].get<1>(buffer);
    REQUIRE(value.has_value());
    CHECK(value->compare("AB") == 0);
  }};
  CHECK(decoder.process(ascii_bytes({"\x06\"AB\0\0\"\n", 8})) == 8);
  CHECK(calls == 1);

  // The padding belongs to the interior, so its rules do not change.
  CHECK(decoder.process(ascii_bytes({"\x06\"A\0B\0\"\n", 8})) == std::unexpected(polyglot::err::id::codec_invalid_format));
}

TEST_CASE("decoder quoted reads only a text through a buffer")
{
  using number = polyglot::value<std::uint16_t, size::quotable<double_quote>, polyglot::codec::ascii::decimal<std::uint16_t>>;
  using required = text_of<size::quoted<double_quote>>;
  using plain_type = polyglot::tuple<size::terminated<'\n'>, comma, polyglot::field<1, plain_text>>;
  using row = polyglot::tuple<size::terminated<'\n'>, comma, polyglot::field<1, text>, polyglot::field<2, number>, polyglot::field<3, cell>, polyglot::field<4, required>>;
  using frame = polyglot::frame<polyglot::field<10, row>, polyglot::field<11, plain_type>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    std::array<char, 4> buffer{};
    const auto fields = data.get<10>();
    CHECK(fields.get<1>(buffer).value().compare("a") == 0);
    CHECK(fields.get<2>() == 42);
    CHECK(ascii_text(*fields.get<3>()).compare("b") == 0);
    CHECK(fields.get<4>(buffer).value().compare("c\"") == 0);

    const auto plain = data.get<11>();
    CHECK(plain.get<1>(buffer).value().compare("\"d\"") == 0);

    static_assert(has_buffer_get<decltype(fields), 1> && !has_get<decltype(fields), 1>);
    static_assert(!has_buffer_get<decltype(fields), 2> && has_get<decltype(fields), 2>);
    static_assert(!has_buffer_get<decltype(fields), 3> && has_get<decltype(fields), 3>);
    static_assert(has_buffer_get<decltype(fields), 4> && !has_get<decltype(fields), 4>);
    static_assert(!has_buffer_get<decltype(fields), 99> && !has_get<decltype(fields), 99>);
    static_assert(!has_buffer_index<decltype(fields)>);
    static_assert(has_buffer_get<decltype(plain), 1> && !has_get<decltype(plain), 1>);
    static_assert(!has_buffer_get<polyglot::frame_data<frame>, 10> && has_get<polyglot::frame_data<frame>, 10>);
  }};
  CHECK(decoder.process(ascii_bytes("\"a\",\"42\",\"b\",\"c\\\"\"\n\"d\"\n")) == 23);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted removes the escapes of an enclosure around a list")
{
  using single_quote = size::quote<size::sequence<'\''>, size::sequence<'\''>, size::sequence<'!'>>;
  using plain_type = polyglot::list<plain_text, 0, 4, size::quotable<double_quote>, comma>;
  using quoted_type = polyglot::list<text_of<size::quotable<single_quote>>, 0, 4, size::quotable<double_quote>, comma>;
  using record_type = polyglot::list<polyglot::tuple<size::implicit, split::delimited<'='>, polyglot::field<1, plain_text>>, 0, 4, size::quotable<double_quote>, comma>;
  using row = polyglot::tuple<size::terminated<'\n'>, comma, polyglot::field<1, plain_type>, polyglot::field<2, quoted_type>, polyglot::field<3, record_type>, polyglot::field<4, plain_type>>;
  using frame = polyglot::frame<polyglot::field<10, row>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    std::array<char, 8> buffer{};
    const auto fields = data.get<10>();

    const auto plain = fields.get<1>();
    REQUIRE(plain.size() == 2);
    CHECK(plain.get(0, buffer).value().compare("a\"b") == 0);
    CHECK(plain.get(1, buffer).value().compare("c") == 0);
    static_assert(has_buffer_index<decltype(plain)> && !has_index<decltype(plain)>);
    static_assert(!has_get<decltype(plain), std::size_t{0}>);

    // The innermost enclosure applies. A plain element belongs to the enclosure around the list.
    const auto quoted = fields.get<2>();
    REQUIRE(quoted.size() == 2);
    CHECK(quoted.get(0, buffer).value().compare("d'e") == 0);
    CHECK(quoted.get(1, buffer).value().compare("f\"!!") == 0);

    const auto records = fields.get<3>();
    REQUIRE(records.size() == 2);
    CHECK(records[1].get<1>(buffer).value().compare("h\"") == 0);

    // This list has no enclosure, so its bytes are plain.
    CHECK(fields.get<4>().get(0, buffer).value().compare("i\\\\") == 0);
  }};
  CHECK(decoder.process(ascii_bytes(R"("a\"b,c","'d!'e',f\"!!","g,h\"",i\\)" "\n")) == 36);
  CHECK(calls == 1);
}

TEST_CASE("decoder quoted forgets the enclosure of an earlier frame")
{
  using inner_type = polyglot::list<plain_text, 0, 4, size::quotable<double_quote>, split::delimited<';'>>;
  using row = polyglot::tuple<size::terminated<'\n'>, comma, polyglot::field<1, text>, polyglot::field<2, inner_type>>;
  using frame = polyglot::frame<polyglot::field<10, row>>;

  std::string_view expected;
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    std::array<char, 8> buffer{};
    CHECK(data.get<10>().get<1>(buffer).value().compare(expected) == 0);
    CHECK(data.get<10>().get<2>().get(1, buffer).value().compare(expected) == 0);
  }};

  expected = "a\\b";
  CHECK(decoder.process(ascii_bytes(R"("a\\b","c;a\\b")" "\n")) == 16);
  expected = "a\\\\b";
  CHECK(decoder.process(ascii_bytes(R"(a\\b,c;a\\b)" "\n")) == 12);
  CHECK(calls == 2);
}

TEST_CASE("decoder quoted does not open an enclosure across a known content")
{
  using wide = size::quote<size::sequence<'#', '#', '#'>, size::sequence<'"'>, size::sequence<'#'>>;
  using part = polyglot::tuple<size::dynamic<1, u8>, split::implicit, polyglot::field<1, text_of<size::quotable<wide>>>>;
  using parts = polyglot::list<part, 0, 4, size::terminated<'\n'>, split::implicit>;
  using frame = polyglot::frame<polyglot::field<10, parts>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    ++calls;

    std::array<char, 2> buffer{};
    CHECK(data.get<10>()[0].get<1>(buffer).value().compare("##") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("\x02##\x02#a\n")) == 7);
  CHECK(calls == 1);
}
