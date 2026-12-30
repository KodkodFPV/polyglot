#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/encoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "ascii.hpp"
#include "written.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <string_view>
#include <optional>
#include <expected>
#include <string>

namespace size = polyglot::size;
namespace split = polyglot::split;
using polyglot::set;

namespace
{
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;
  using plain_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>>;
  using doubled_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'"'>>;
  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>, size::sequence<'\\'>>;
  using long_quote = size::quote<size::sequence<'<', '<'>, size::sequence<'>', '>'>, size::sequence<'%', '%'>>;

  template<typename Policy>
  using text = polyglot::value<std::string_view, Policy, polyglot::codec::ascii::text>;

  using number = polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>;

  template<typename... Fields>
  using row_frame = polyglot::frame<polyglot::field<0, polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, Fields...>>>;

  // Writes a text in these quotes into an output of this size.
  template<typename Quote>
  std::expected<std::string, polyglot::err::id> write_quoted(std::string_view value, std::size_t room = 512)
  {
    return write_text<polyglot::frame<polyglot::field<1, text<size::quoted<Quote>>>>>([&](auto& data) { return data.fill(set<1, Quote>(value)); }, room);
  }
}

TEST_CASE("encoder puts an element into the named quotes")
{
  using frame = polyglot::frame<polyglot::field<1, text<size::quotable<double_quote, brackets>>>, polyglot::stop<';'>>;

  CHECK(write_text<frame>([](auto& data) { return data.fill(set<1, double_quote>("home")); }) == "\"home\";");
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<1, brackets>("home")); }) == "[home];");
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<1>("home")); }) == "home;");
}

TEST_CASE("encoder supports quotes with different markers")
{
  CHECK(write_quoted<brackets>("a,b") == "[a,b]");
  CHECK(write_quoted<long_quote>("a,b") == "<<a,b>>");
  CHECK(write_quoted<double_quote>("") == "\"\"");
}

TEST_CASE("encoder puts numbers and tuples into quotes")
{
  using quoted_number = polyglot::value<std::uint16_t, size::quoted<double_quote>, polyglot::codec::ascii::decimal<std::uint16_t>>;
  using point = polyglot::tuple<size::quoted<brackets>, split::delimited<','>, polyglot::field<1, number>, polyglot::field<2, number>>;
  using frame = row_frame<polyglot::field<1, quoted_number>, polyglot::field<2, point>>;

  CHECK(write_text<frame>([](auto& data) { return data.fill(set<0>(set<1, double_quote>(42), set<2, brackets>(set<1>(1), set<2>(2)))); }) == "\"42\",[1,2]\n");
}

TEST_CASE("encoder omits a quoted element")
{
  using frame = row_frame<polyglot::field<1, text<size::quoted<double_quote>>>, polyglot::field<2, number>>;

  CHECK(write_text<frame>([](auto& data) { return data.fill(set<0>(set<1>(std::nullopt), set<2>(1))); }) == ",1\n");
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<0>(set<1, double_quote>(std::optional<std::string_view>{}), set<2>(1))); }) == ",1\n");
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<0>(set<1, double_quote>(std::optional{"a,b"}), set<2>(1))); }) == "\"a,b\",1\n");
}

TEST_CASE("encoder does not change bytes in quotes")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::quoted<double_quote>>>>;
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<1, double_quote>(ascii_bytes(R"(a\"b)"))); }) == R"("a\"b")");
}

TEST_CASE("encoder escapes closing markers and escapes in a text")
{
  CHECK(write_quoted<double_quote>(R"(C:\"x")") == R"("C:\\\"x\"")");
  CHECK(write_quoted<double_quote>(R"("")") == R"("\"\"")");
  CHECK(write_quoted<double_quote>("no marker") == "\"no marker\"");
}

TEST_CASE("encoder does not escape an opening marker")
{
  CHECK(write_quoted<brackets>("a[b]c") == R"([a[b\]c])");
}

TEST_CASE("encoder doubles a marker that is its own escape")
{
  CHECK(write_quoted<doubled_quote>(R"(a"b)") == R"("a""b")");
  CHECK(write_quoted<doubled_quote>(R"("")") == R"("""""")");
}

TEST_CASE("encoder escapes sequences of several bytes from left to right")
{
  CHECK(write_quoted<long_quote>("a>>b") == "<<a%%>>b>>");
  CHECK(write_quoted<long_quote>("a>b%c") == "<<a>b%c>>");
  CHECK(write_quoted<long_quote>(">>>%%%") == "<<%%>>>%%%%%>>");
}

TEST_CASE("encoder does not protect a text that ends like a longer closing marker")
{
  // The decoder finds the closing marker one byte earlier.
  CHECK(write_quoted<long_quote>("a>") == "<<a>>>");
}

TEST_CASE("encoder leaves the markers of quotes further outside in a text")
{
  // Only the innermost quotes count. The decoder does not look for the outer ones inside them.
  using texts = polyglot::list<text<size::quoted<brackets>>, 0, 4, size::quoted<double_quote>, split::delimited<','>>;
  using frame = polyglot::frame<polyglot::field<1, texts>>;
  const auto written = write_text<frame>([](auto& data)
  {
    return data.fill(set<1, double_quote>([](polyglot::list_builder<texts>& list) { list.append<brackets>("a\"b"); }));
  });
  REQUIRE(written == R"("[a"b]")");

  bool is_equal = false;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    std::array<char, 8> buffer{};
    is_equal = data.get<1>().size() == 1 && data.get<1>().get(0, buffer) == std::string_view{"a\"b"};
  }};
  CHECK(decoder.process(ascii_bytes(*written)) == written->size());
  CHECK(is_equal);
}

TEST_CASE("encoder writes a text as given if its quotes have no escape")
{
  CHECK(write_quoted<plain_quote>(R"(a"b)") == R"("a"b")");
}

TEST_CASE("encoder needs exactly the room of an escaped text")
{
  const std::string_view value = R"("a\)";
  CHECK(write_quoted<double_quote>(value, 7) == R"("\"a\\")");
  for (std::size_t room = 0; room < 7; ++room)
    CHECK(write_quoted<double_quote>(value, room) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("encoder counts escapes in a fixed size")
{
  using pair = polyglot::tuple<size::quoted<double_quote>, split::implicit, polyglot::field<1, text<size::fixed<4>>>, polyglot::field<2, text<size::fixed<2>>>>;
  using frame = polyglot::frame<polyglot::field<0, pair>>;
  auto write = [](std::string_view first) { return write_text<frame>([&](auto& data) { return data.fill(set<0, double_quote>(set<1>(first), set<2>("xy"))); }); };

  using namespace std::string_literals;
  CHECK(write("a\"") == "\"a\\\"\0xy\""s);
  CHECK(write("ab\"") == "\"ab\\\"xy\""s);
  CHECK(write("abc\"") == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("encoder uses the innermost quotes for a text")
{
  // Behind the inner tuple, the outer quotes apply again.
  using inner = polyglot::tuple<size::quoted<brackets>, split::delimited<';'>, polyglot::field<1, text<size::implicit>>, polyglot::field<2, text<size::implicit>>>;
  using outer = polyglot::tuple<size::quoted<double_quote>, split::delimited<','>, polyglot::field<1, inner>, polyglot::field<2, text<size::implicit>>>;
  using frame = polyglot::frame<polyglot::field<0, outer>>;

  CHECK(write_text<frame>([](auto& data) { return data.fill(set<0, double_quote>(set<1, brackets>(set<1>("a\"]"), set<2>("b")), set<2>("c\"]"))); }) == R"("[a"\];b],c\"]")");
}

TEST_CASE("encoder puts a list into the named quotes")
{
  using cells = polyglot::list<number, 0, 4, size::quotable<double_quote, brackets>, split::delimited<'|'>>;
  using frame = row_frame<polyglot::field<1, cells>, polyglot::field<2, number>>;

  CHECK(write_text<frame>([](auto& data) { return data.fill(set<0>(set<1, brackets>(std::array{1, 6}), set<2>(3))); }) == "[1|6],3\n");
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<0>(set<1>(std::array{1, 6}), set<2>(3))); }) == "1|6,3\n");

  using enclosed = polyglot::frame<polyglot::field<1, polyglot::list<number, 0, 4, size::quoted<double_quote>, split::delimited<','>>>>;
  CHECK(write_text<enclosed>([](auto& data) { return data.fill(set<1, double_quote>(std::array{1, 2, 3})); }) == "\"1,2,3\"");
}

TEST_CASE("encoder puts each element into its named quotes")
{
  using texts = polyglot::list<text<size::quoted<double_quote, brackets>>, 0, 4, size::terminated<'\n'>, split::delimited<','>>;
  using frame = polyglot::frame<polyglot::field<1, texts>>;

  CHECK(write_text<frame>([](auto& data)
  {
    return data.fill(set<1>([](polyglot::list_builder<texts>& list)
    {
      list.append<brackets>("a,b");
      list.append<brackets>("c");
      list.append<double_quote>("d]");
      list.append(std::nullopt);
    }));
  }) == "[a,b],[c],\"d]\",\n");
}

TEST_CASE("encoder escapes the texts of an enclosed list")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::list<text<size::implicit>, 0, 4, size::quoted<double_quote>, split::delimited<','>>>>;
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<1, double_quote>(std::array{"a\"b", "c"})); }) == R"("a\"b,c")");
}

TEST_CASE("encoder counts escapes in a prefix")
{
  using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
  using frame = polyglot::frame<polyglot::field<1, polyglot::list<text<size::dynamic<1, u8>>, 0, 4, size::quoted<double_quote>, split::implicit>>>;
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<1, double_quote>(std::array{"a\"b", "c"})); }) == "\"\x04" "a\\\"b\x01" "c\"");
}
