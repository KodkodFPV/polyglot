#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include "ascii.hpp"

#include <cstdint>
#include <cstddef>
#include <initializer_list>
#include <utility>
#include <array>
#include <string_view>
#include <span>
#include <optional>
#include <expected>
#include <string>
#include <vector>

namespace size = polyglot::size;
using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

template<typename Policy>
void check_exact_enum(std::span<const std::uint8_t> valid, std::span<const std::uint8_t> invalid)
{
  using status = polyglot::field<7, polyglot::enumeration<int, Policy, polyglot::case_byte<1, 'A'>, polyglot::case_byte<2, 'A', 0>>>;
  using frame = polyglot::frame<status, polyglot::stop<'!'>>;
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) {
    ++calls;
    CHECK(data.template get<7>().value() == 2);
    REQUIRE(data.template get<7>().has_value());
  }};
  for (std::size_t count = 0; count < valid.size(); ++count)
  {
    CAPTURE(count);
    CHECK(decoder.process(valid.first(count)) == std::unexpected(polyglot::err::decoder::frame_not_ready));
    CHECK(calls == 0);
  }
  CHECK(decoder.process(valid) == valid.size());
  CHECK(calls == 1);
  CHECK(decoder.process(invalid) == std::unexpected(polyglot::err::field::invalid_enum));
  CHECK(calls == 1);
  CHECK(decoder.process(valid) == valid.size());
  CHECK(calls == 2);
}

TEST_CASE("decoder fixed enumeration matches the sequence and requires zero padding")
{
  using status = polyglot::field<7, polyglot::enumeration<int, size::fixed<4>, polyglot::case_byte<1, 'A'>, polyglot::case_byte<2, 'O', 'K'>>>;
  using frame = polyglot::frame<status>;
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) {
    ++calls;
    CHECK(data.get<7>().value() == 2);
  }};
  const std::array<std::uint8_t, 5> valid{'O', 'K', 0, 0, 0xFF};
  for (std::size_t count = 0; count < 4; ++count)
  {
    CHECK(decoder.process(std::span{valid}.first(count)) == std::unexpected(polyglot::err::decoder::frame_not_ready));
    CHECK(calls == 0);
  }
  CHECK(decoder.process(valid) == 4);
  CHECK(calls == 1);
  for (const auto& invalid : {std::array<std::uint8_t, 4>{'O', 'K', ' ', ' '}, std::array<std::uint8_t, 4>{'O', 'K', 0, 1}, std::array<std::uint8_t, 4>{'X', 0, 0, 0}})
  {
    CHECK(decoder.process(invalid) == std::unexpected(polyglot::err::field::invalid_enum));
    CHECK(calls == 1);
  }
  CHECK(decoder.process(valid) == 4);
  CHECK(calls == 2);
}

TEST_CASE("decoder dynamic enumeration excludes its prefix and preserves trailing zeros")
{
  const std::array<std::uint8_t, 4> valid{2, 'A', 0, '!'};
  const std::array<std::uint8_t, 5> invalid{3, 'A', 0, 0, '!'};
  check_exact_enum<size::dynamic<1, u8>>(valid, invalid);
}

TEST_CASE("decoder terminated enumeration excludes its terminator and preserves trailing zeros")
{
  const std::array<std::uint8_t, 5> valid{'A', 0, '\r', '\n', '!'};
  const std::array<std::uint8_t, 6> invalid{'A', 0, 0, '\r', '\n', '!'};
  check_exact_enum<size::terminated<'\r', '\n'>>(valid, invalid);
}

TEST_CASE("decoder size::implicit enumeration uses the marker boundary and preserves trailing zeros")
{
  const std::array<std::uint8_t, 3> valid{'A', 0, '!'};
  const std::array<std::uint8_t, 4> invalid{'A', 0, 0, '!'};
  check_exact_enum<size::implicit>(valid, invalid);
}

template<typename Policy>
void check_empty_enum(std::span<const std::uint8_t> input)
{
  using status = polyglot::field<7, polyglot::enumeration<int, Policy, polyglot::case_byte<0>>>;
  using frame = polyglot::frame<status, polyglot::stop<'!'>>;
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) {
    ++calls;
    CHECK(data.template get<7>().value() == 0);
  }};
  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("decoder bounded enumeration accepts empty cases inside nonempty frames")
{
  const std::array<std::uint8_t, 1> marker{'!'};
  const std::array<std::uint8_t, 2> dynamic{0, '!'};
  const std::array<std::uint8_t, 2> terminated{';', '!'};
  const std::array<std::uint8_t, 3> padded{0, 0, '!'};
  check_empty_enum<size::fixed<2>>(padded);
  check_empty_enum<size::dynamic<1, u8>>(dynamic);
  check_empty_enum<size::terminated<';'>>(terminated);
  check_empty_enum<size::implicit>(marker);
}

template<typename... Cases>
void check_matched(std::string_view input, std::expected<std::size_t, polyglot::error> result, std::optional<int> value = std::nullopt)
{
  using status = polyglot::field<7, polyglot::enumeration<int, size::matched, Cases...>>;
  using frame = polyglot::frame<status>;
  std::optional<int> received;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) { received = data.template get<7>(); }};
  CAPTURE(std::string{input});
  CHECK(decoder.process(ascii_bytes(input)) == result);
  CHECK(received == value);
}

TEST_CASE("decoder matched enumeration ends its field after the case")
{
  using status = polyglot::field<7, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "OK">, polyglot::case_str<2, "+CREG: ">>>;
  using frame = polyglot::frame<status, polyglot::field<8, polyglot::value<std::uint8_t, size::fixed<1>, u8>>>;
  int expected = 0;
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) {
    ++calls;
    CHECK(data.get<7>() == expected);
    CHECK(data.get<8>() == 7);
  }};
  for (std::string_view input : {"OK\x07", "+CREG: \x07"})
  {
    ++expected;
    for (std::size_t count = 0; count < input.size(); ++count)
      CHECK(decoder.process(ascii_bytes(input.substr(0, count))) == std::unexpected(polyglot::err::decoder::frame_not_ready));
    CHECK(decoder.process(ascii_bytes(input)) == input.size());
  }
  CHECK(calls == 2);
}

TEST_CASE("decoder matched enumeration prefers the longest case in any order")
{
  using a = polyglot::case_str<1, "A">;
  using ab = polyglot::case_str<2, "AB">;
  using abcd = polyglot::case_str<3, "ABCD">;

  check_matched<a, ab>("AB", 2, 2);
  check_matched<ab, a>("AB", 2, 2);
  check_matched<a, ab>("AX", 1, 1);
  check_matched<ab, a>("AX", 1, 1);

  // The longest case fails at its last byte, so the longest complete one remains.
  check_matched<a, ab, abcd>("ABCX", 2, 2);
  check_matched<abcd, ab, a>("ABCX", 2, 2);
}

TEST_CASE("decoder matched enumeration waits only for a case that is still possible")
{
  using a = polyglot::case_str<1, "A">;
  using ab = polyglot::case_str<2, "AB">;
  using ok = polyglot::case_str<1, "OK">;
  using creg = polyglot::case_str<2, "+CREG">;
  using csq = polyglot::case_str<3, "+CSQ">;

  // A longer case that differs from the received bytes does not delay a complete one.
  check_matched<ok, creg>("OK", 2, 1);
  check_matched<creg, ok>("OK", 2, 1);

  check_matched<a, ab>("A", std::unexpected(polyglot::err::decoder::frame_not_ready));
  check_matched<ab, a>("A", std::unexpected(polyglot::err::decoder::frame_not_ready));
  check_matched<creg, csq>("", std::unexpected(polyglot::err::decoder::frame_not_ready));
  check_matched<creg, csq>("+C", std::unexpected(polyglot::err::decoder::frame_not_ready));

  check_matched<creg, csq>("+X", std::unexpected(polyglot::err::field::invalid_enum));
  check_matched<creg, csq>("+CX", std::unexpected(polyglot::err::field::invalid_enum));
}

TEST_CASE("decoder matched enumeration does not revise its case after a later failure")
{
  using status = polyglot::field<7, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">, polyglot::case_str<2, "AB">>>;
  using frame = polyglot::frame<status, polyglot::stop<'B'>>;
  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const auto&) { ++calls; }};
  CHECK(decoder.process(ascii_bytes("ABC")) == std::unexpected(polyglot::err::field::invalid_stop));
  CHECK(calls == 0);
  CHECK(decoder.process(ascii_bytes("ABB")) == 3);
  CHECK(calls == 1);
}

TEST_CASE("decoder matched enumeration considers only cases that fit its region")
{
  SECTION("the shorter case is complete at the end of the region")
  {
    using status = polyglot::field<7, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">, polyglot::case_str<2, "AB">>>;
    using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, status>;
    std::optional<int> received;
    polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) { received = data.get<7>(); }};
    CHECK(decoder.process(ascii_bytes("\x02" "A")) == std::unexpected(polyglot::err::decoder::frame_not_ready));
    CHECK_FALSE(received.has_value());
    CHECK(decoder.process(ascii_bytes("\x01" "A")) == 2);
    CHECK(received == 1);
    CHECK(decoder.process(ascii_bytes("\x01" "AB")) == 2);
    CHECK(received == 1);
    CHECK(decoder.process(ascii_bytes("\x02" "AB")) == 3);
    CHECK(received == 2);
  }
  SECTION("no case fits")
  {
    using status = polyglot::field<7, polyglot::enumeration<int, size::matched, polyglot::case_str<2, "AB">>>;
    using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, status>;
    std::size_t calls = 0;
    polyglot::decoder decoder{frame{}, [&](const auto&) { ++calls; }};
    CHECK(decoder.process(ascii_bytes("\x01")) == std::unexpected(polyglot::err::field::invalid_enum));
    CHECK(decoder.process(ascii_bytes("\x01" "A")) == std::unexpected(polyglot::err::field::invalid_enum));
    CHECK(calls == 0);
  }
  SECTION("the rest of the region belongs to the next field")
  {
    using status = polyglot::field<7, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">, polyglot::case_str<2, "BCD">>>;
    using frame = polyglot::frame<polyglot::length<1, 2, 1, u8>, status, polyglot::field<8, polyglot::bytes<size::implicit>>>;
    std::size_t calls = 0;
    polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) {
      ++calls;
      CHECK(data.get<7>() == 2);
      CHECK(ascii_text(*data.get<8>()).compare("12") == 0);
    }};
    CHECK(decoder.process(ascii_bytes("\x05" "BCD12")) == 6);
    CHECK(calls == 1);
  }
}

TEST_CASE("decoder matched enumeration must use its complete position")
{
  using status = polyglot::field<7, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "OK">, polyglot::case_str<2, "OK12">>>;
  using row = polyglot::tuple<size::terminated<'\n'>, polyglot::split::delimited<','>, status, polyglot::field<8, polyglot::bytes<size::implicit>>>;
  using frame = polyglot::frame<polyglot::field<1, row>>;
  std::optional<int> received;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) { received = data.get<1>().get<7>(); }};
  CHECK(decoder.process(ascii_bytes("OK1,2\n")) == std::unexpected(polyglot::err::decoder::invalid_separator));
  CHECK_FALSE(received.has_value());
  CHECK(decoder.process(ascii_bytes("OK,2\n")) == 5);
  CHECK(received == 1);
}

TEST_CASE("decoder matched enumeration may contain the sequences around it")
{
  using status = polyglot::field<7, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">, polyglot::case_str<2, "A,B">, polyglot::case_str<3, "C\n">>>;
  using row = polyglot::tuple<size::terminated<'\n'>, polyglot::split::delimited<','>, status, polyglot::field<8, polyglot::bytes<size::implicit>>>;
  using frame = polyglot::frame<polyglot::field<1, row>>;
  std::optional<int> received;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data)
  {
    received = data.get<1>().get<7>();
    CHECK(ascii_text(*data.get<1>().get<8>()).compare("1") == 0);
  }};
  CHECK(decoder.process(ascii_bytes("A,B,1\n")) == 6);
  CHECK(received == 2);
  CHECK(decoder.process(ascii_bytes("A,1\n")) == 4);
  CHECK(received == 1);
  CHECK(decoder.process(ascii_bytes("C\n,1\n")) == 5);
  CHECK(received == 3);
}

TEST_CASE("decoder matched enumeration uses its empty case when no other one can match")
{
  using status = polyglot::field<7, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "+CSQ: ">, polyglot::case_str<0, "">>>;
  using frame = polyglot::frame<status, polyglot::field<8, polyglot::bytes<size::implicit>>, polyglot::stop<'\r', '\n'>>;
  std::optional<int> received;
  std::string text;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) {
    received = data.get<7>();
    text = ascii_text(*data.get<8>());
  }};

  CHECK(decoder.process(ascii_bytes("+CXY\r\n")) == 6);
  CHECK(received == 0);
  CHECK(text == "+CXY");

  received.reset();
  for (std::string_view input : {"", "+", "+CS", "+CSQ:", "+CSQ: ", "+CSQ: 21\r"})
    CHECK(decoder.process(ascii_bytes(input)) == std::unexpected(polyglot::err::decoder::frame_not_ready));
  CHECK_FALSE(received.has_value());

  CHECK(decoder.process(ascii_bytes("+CSQ: 21\r\n")) == 10);
  CHECK(received == 1);
  CHECK(text == "21");

  CHECK(decoder.process(ascii_bytes("\r\n")) == 2);
  CHECK(received == 0);
  CHECK(text.empty());
}

TEST_CASE("decoder matched enumeration with an empty case lets the next member open its enclosure")
{
  using key = polyglot::field<7, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">, polyglot::case_str<0, "">>>;
  using text = polyglot::field<8, polyglot::bytes<size::quoted<size::quote<size::sequence<'"'>, size::sequence<'"'>>>>>;
  using item = polyglot::tuple<size::implicit, polyglot::split::implicit, key, text>;
  using items = polyglot::list<item, 0, 3, size::implicit, polyglot::split::delimited<','>>;
  using frame = polyglot::frame<polyglot::field<1, items>, polyglot::field<2, polyglot::bytes<size::fixed<2>>>, polyglot::stop<'\n'>>;
  std::vector<std::pair<int, std::string>> received;
  std::string suffix;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) {
    received.clear();
    for (std::size_t i = 0; i < data.get<1>().size(); ++i)
      received.emplace_back(data.get<1>()[i].get<7>().value(), ascii_text(data.get<1>()[i].get<8>().value()));
    suffix = ascii_text(data.get<2>().value());
  }};

  // The stop inside an enclosure stands two bytes behind the start of its element, like the one behind the last field.
  CHECK(decoder.process(ascii_bytes("\"a\nb\"XY\n")) == 8);
  CHECK(received == std::vector<std::pair<int, std::string>>{{0, "a\nb"}});
  CHECK(suffix == "XY");

  CHECK(decoder.process(ascii_bytes("A\"q\",\"\nb\"XY\n")) == 12);
  CHECK(received == std::vector<std::pair<int, std::string>>{{1, "q"}, {0, "\nb"}});
  CHECK(suffix == "XY");

  // The list cannot be empty here, because its elements need their quotes.
  CHECK(decoder.process(ascii_bytes("XY\n")) == std::unexpected(polyglot::err::decoder::invalid_quote));
}

TEST_CASE("decoder list of matched enumerations ends when an empty case makes no progress")
{
  using items = polyglot::list<polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">, polyglot::case_str<0, "">>, 0, 3, size::implicit, polyglot::split::implicit>;
  using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, polyglot::field<1, items>>;
  std::size_t count = 0;
  polyglot::decoder decoder{frame{}, [&](const polyglot::frame_data<frame>& data) { count = data.get<1>().size(); }};
  CHECK(decoder.process(ascii_bytes("\x02" "AX")) == std::unexpected(polyglot::err::decoder::invalid_count));
  CHECK(count == 0);
  CHECK(decoder.process(ascii_bytes("\x02" "AA")) == 3);
  CHECK(count == 2);
}
