#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_template_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/encoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>
#include <polyglot/schema/frame.hpp>
#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>

#include "application_error.hpp"
#include "ascii.hpp"
#include "checksum.hpp"
#include "error_text.hpp"
#include "written.hpp"

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <string_view>
#include <span>
#include <expected>
#include <string>
#include <vector>

namespace
{
  namespace err = polyglot::err;
  namespace size = polyglot::size;
  namespace split = polyglot::split;
  using polyglot::set;

  using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;

  template<typename Policy>
  using text = polyglot::value<std::string_view, Policy, polyglot::codec::ascii::text>;

  template<typename Policy>
  using decimal = polyglot::value<std::uint16_t, Policy, polyglot::codec::ascii::decimal<std::uint16_t>>;

  template<typename Element>
  using sole_frame = polyglot::frame<polyglot::field<1, Element>, polyglot::stop<'!'>>;

  using number_frame = polyglot::frame<polyglot::start<2>, polyglot::field<1, polyglot::value<std::uint8_t, size::fixed<1>, u8>>>;

  // Rejects 13 in both directions with an error of the application.
  template<typename Error>
  struct superstitious
  {
    using value_type = std::uint8_t;

    static constexpr bool accepts_size(std::size_t size) { return size == 1; }

    std::expected<std::uint8_t, Error> decode(std::span<const std::uint8_t> bytes) const
    {
      if (bytes[0] == 13)
        return std::unexpected(application_error::forbidden_value);

      return bytes[0];
    }

    std::expected<std::size_t, Error> encode(std::uint8_t value, std::span<std::uint8_t> output) const
    {
      if (value == 13)
        return std::unexpected(application_error::forbidden_value);

      output[0] = value;
      return 1;
    }
  };

  // Takes the error of a call without a conversion in the source, as an application would.
  void check_error(polyglot::error error, std::uint32_t context, int number, std::string_view message)
  {
    CHECK(error.failure());
    CHECK(error.context() == context);
    CHECK(error.value() == number);
    CHECK(error.description().compare(message) == 0);
  }

  auto reject_frame = [](const auto&) { FAIL("an invalid frame was delivered"); };
}

TEST_CASE("the error of a call compares with the IDs of every module")
{
  polyglot::decoder decoder{number_frame{}, reject_frame};
  const auto result = decoder.process(std::array<std::uint8_t, 1>{2});
  REQUIRE(!result);
  CHECK(result.error() == err::decoder::frame_not_ready);

  // The same number in another module.
  CHECK(result.error() != err::codec::invalid_size);
  CHECK(result.error() != err::field::invalid_start);
}

TEST_CASE("the errors of all calls have the number, the text, and the context of their module")
{
  polyglot::decoder decoder{number_frame{}, reject_frame};
  const auto parsed = decoder.process(ascii_bytes("xy"));
  REQUIRE(!parsed);
  check_error(parsed.error(), 0x504C4746, static_cast<int>(err::field::invalid_start), polyglot::field_error{err::field::invalid_start}.message());

  polyglot::encoder encoder{number_frame{}, [](auto& data) { return data.fill(set<1>(7)); }};
  std::array<std::uint8_t, 1> output{};
  const auto written = encoder.process(output);
  REQUIRE(!written);
  check_error(written.error(), 0x504C4746, static_cast<int>(err::field::output_buffer_too_small), polyglot::field_error{err::field::output_buffer_too_small}.message());

  polyglot::encoder converter{number_frame{}, [](auto& data) { return data.fill(set<1>(300)); }};
  const auto converted = converter.process(output);
  REQUIRE(!converted);
  check_error(converted.error(), 0x504C4745, static_cast<int>(err::encoder::value_out_of_range), elib::error{err::encoder::value_out_of_range}.message());

  std::size_t calls = 0;
  polyglot::decoder text_decoder{sole_frame<text<size::terminated<'\n'>>>{}, [&](const auto& data)
  {
    ++calls;
    std::array<char, 1> room{};
    const auto name = data.template get<1>(room);
    REQUIRE(!name);
    check_error(name.error(), 0x504C4756, static_cast<int>(err::data::output_buffer_too_small), polyglot::data_error{err::data::output_buffer_too_small}.message());
  }};
  CHECK(text_decoder.process(ascii_bytes("ab\n!")) == 4);
  CHECK(calls == 1);
}

TEMPLATE_TEST_CASE("an error of an own codec leaves both calls unchanged", "", elib::error<application_error>, polyglot::error)
{
  using frame = sole_frame<polyglot::value<std::uint8_t, size::fixed<1>, superstitious<TestType>>>;

  polyglot::decoder decoder{frame{}, reject_frame};
  const auto parsed = decoder.process(std::array<std::uint8_t, 2>{13, '!'});
  REQUIRE(!parsed);
  check_error(parsed.error(), 0x41505001, 2, "forbidden value");

  const auto written = write_bytes<frame>([](auto& data) { return data.fill(set<1>(13)); });
  REQUIRE(!written);
  check_error(written.error(), 0x41505001, 2, "forbidden value");

  CHECK(write_bytes<frame>([](auto& data) { return data.fill(set<1>(12)); }) == std::vector<std::uint8_t>{12, '!'});
}

TEST_CASE("an error of the codec of a calculated field leaves both calls unchanged")
{
  using codec = superstitious<elib::error<application_error>>;
  using payload = polyglot::field<1, polyglot::bytes<size::implicit>>;
  using length_frame = polyglot::frame<polyglot::length<1, 1, 1, codec>, payload>;
  using prefix_frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::dynamic<1, codec>>>>;
  using checksum_frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::fixed<1>>>, polyglot::checksum<std::uint8_t, 1, 0, 0, codec, checksum8>>;

  constexpr auto forbidden = std::unexpected(application_error::forbidden_value);

  polyglot::decoder with_length{length_frame{}, reject_frame};
  CHECK(with_length.process(std::array<std::uint8_t, 1>{13}) == forbidden);
  polyglot::decoder with_prefix{prefix_frame{}, reject_frame};
  CHECK(with_prefix.process(std::array<std::uint8_t, 1>{13}) == forbidden);
  polyglot::decoder with_checksum{checksum_frame{}, reject_frame};
  CHECK(with_checksum.process(std::array<std::uint8_t, 2>{13, 13}) == forbidden);

  const std::array<std::uint8_t, 13> content{};
  auto fill = [&](auto& data) { return data.fill(set<1>(content)); };
  CHECK(write_bytes<length_frame>(fill) == forbidden);
  CHECK(write_bytes<prefix_frame>(fill) == forbidden);
  CHECK(write_bytes<checksum_frame>([](auto& data) { return data.fill(set<1>(std::array<std::uint8_t, 1>{13})); }) == forbidden);
}

TEST_CASE("an error passes through the field and the encoder unchanged")
{
  using name = text<size::implicit>;
  std::array<std::uint8_t, 2> output{};

  constexpr auto no_room = std::unexpected(err::codec::output_buffer_too_small);
  CHECK(polyglot::codec::ascii::text{}.encode("abc", output) == no_room);
  CHECK(name::encode("abc", output) == no_room);
  CHECK(write_text<sole_frame<name>>([](auto& data) { return data.fill(set<1>("abc")); }, 2) == no_room);
}

TEST_CASE("a codec without room in its field reports it in every output")
{
  auto write = [](std::size_t room) { return write_text<sole_frame<decimal<size::fixed<2>>>>([](auto& data) { return data.fill(set<1>(123)); }, room); };

  CHECK(write(32) == std::unexpected(err::codec::output_buffer_too_small));
  CHECK(write(2) == std::unexpected(err::codec::output_buffer_too_small));

  // The room for the whole field comes first.
  CHECK(write(1) == std::unexpected(err::field::output_buffer_too_small));
}

TEST_CASE("every part of a frame may lack its room")
{
  // Marks the bytes that a codec writes into all the free room.
  struct range
  {
    std::size_t first = 0;
    std::size_t last = 0;
  };

  // Writes the frame into every smaller output.
  auto check = []<typename Frame>(Frame, const std::string& expected, std::vector<range> open_values, auto fill)
  {
    REQUIRE(write_text<Frame>(fill, expected.size()) == expected);

    for (std::size_t room = 0; room < expected.size(); ++room)
    {
      INFO(expected << " in " << room);
      const bool is_in_value = std::ranges::any_of(open_values, [&](const range& value) { return value.first <= room && room < value.last; });
      const polyglot::error error = is_in_value ? polyglot::error{err::codec::output_buffer_too_small} : polyglot::error{err::field::output_buffer_too_small};
      CHECK(write_text<Frame>(fill, room) == std::unexpected(error));
    }
  };

  using polyglot::field;
  using polyglot::frame;

  auto number = [](auto& data) { return data.fill(set<1>(123)); };
  auto letters = [](auto& data) { return data.fill(set<1>("abc")); };

  check(frame<polyglot::start<'<', '<'>, field<1, text<size::fixed<3>>>, polyglot::stop<'>', '>'>, polyglot::delimiter<'\r', '\n'>>{}, "<<abc>>\r\n", {}, letters);
  check(sole_frame<decimal<size::implicit>>{}, "123!", {{0, 3}}, number);
  check(sole_frame<decimal<size::terminated<';', ';'>>>{}, "123;;!", {{0, 3}}, number);
  check(sole_frame<text<size::implicit>>{}, "abc!", {{0, 3}}, letters);
  check(sole_frame<polyglot::value<std::uint16_t, size::implicit, polyglot::codec::bin::integer_le<std::uint16_t>>>{}, "AB!", {}, [](auto& data) { return data.fill(set<1>(0x4241)); });
  check(sole_frame<text<size::dynamic<2, polyglot::codec::ascii::decimal<std::uint8_t, 2>>>>{}, "03abc!", {{2, 5}}, letters);
  check(sole_frame<text<size::fixed<4>>>{}, std::string{"abc\0!", 5}, {}, letters);
  check(sole_frame<polyglot::bytes<size::implicit>>{}, "abc!", {}, [](auto& data) { return data.fill(set<1>(ascii_bytes("abc"))); });
  check(sole_frame<polyglot::enumeration<int, size::fixed<3>, polyglot::case_str<1, "OK">>>{}, std::string{"OK\0!", 4}, {}, [](auto& data) { return data.fill(set<1>(1)); });

  // The codec writes the three characters without the escape.
  check(sole_frame<text<size::quoted<double_quote>>>{}, "\"a\\\"b\"!", {{1, 4}}, [](auto& data) { return data.fill(set<1, double_quote>("a\"b")); });

  using row = polyglot::tuple<size::terminated<'\n'>, split::delimited<',', ' '>, field<2, decimal<size::implicit>>, field<3, text<size::implicit>>>;
  check(sole_frame<row>{}, "12, ab\n!", {{0, 2}, {4, 6}}, [](auto& data) { return data.fill(set<1>(set<2>(12), set<3>("ab"))); });

  using texts = polyglot::list<text<size::implicit>, 1, 4, size::quoted<double_quote>, split::delimited<','>>;
  check(sole_frame<texts>{}, "\"a,bc,d\"!", {{1, 2}, {3, 5}, {6, 7}}, [](auto& data) { return data.fill(set<1, double_quote>(std::array{"a", "bc", "d"})); });

  using digits = polyglot::codec::ascii::decimal<std::uint8_t, 2>;
  check(frame<polyglot::length<1, 1, 2, digits>, field<1, text<size::implicit>>, polyglot::checksum<std::uint8_t, 1, 0, 0, u8, checksum8>>{}, "03abcc", {{2, 5}}, letters);
}
