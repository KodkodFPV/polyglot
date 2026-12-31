#include <catch2/catch_test_macros.hpp>

#include <elib/error.h>

#include <polyglot/error.hpp>
#include <polyglot/decoder.hpp>
#include <polyglot/encoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_text.hpp>
#include <polyglot/schema/frame.hpp>
#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>

#include "ascii.hpp"
#include "error_text.hpp"

#include <cstdint>
#include <cstddef>
#include <array>
#include <string_view>

namespace
{
  using polyglot::err::id;

  // Calls the function with every ID. content_unknown is the last one.
  void for_each_id(auto check)
  {
    for (int number = 1; number <= static_cast<int>(id::content_unknown); ++number)
    {
      INFO("number " << number);
      check(static_cast<id>(number), number);
    }
  }

  // Takes the error of a call without a conversion in the source, as an application would.
  void check_code(elib::error_code_ext code, id expected)
  {
    CHECK(code.failure());
    CHECK(code.value() == static_cast<int>(expected));
    CHECK(code.context() == 0x504C4754);
    CHECK(code.description().compare(polyglot::error{expected}.message()) == 0);
  }

  namespace size = polyglot::size;
  using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
  using number_frame = polyglot::frame<polyglot::start<2>, polyglot::field<1, polyglot::value<std::uint8_t, size::fixed<1>, u8>>>;
  using text_frame = polyglot::frame<polyglot::field<1, polyglot::value<std::string_view, size::terminated<'\n'>, polyglot::codec::ascii::text>>>;
}

TEST_CASE("every ID is a failure with a number that is not 0")
{
  CHECK(static_cast<int>(id::field_invalid_start) == 1);

  for_each_id([](id value, int number)
  {
    const polyglot::error error = value;
    CHECK(error.raw() == number);
    CHECK(error.failure());
  });
}

TEST_CASE("every ID has a text")
{
  for_each_id([](id value, int) { CHECK_FALSE(polyglot::error{value}.message().empty()); });
}

TEST_CASE("every ID becomes a common code with the context of polyglot")
{
  STATIC_CHECK(polyglot::err::context == 0x504C4754);

  for_each_id([](id value, int number)
  {
    const polyglot::error error = value;
    const elib::error_code_ext code = error;
    CHECK(code.failure());
    CHECK(code.value() == number);
    CHECK(code.context() == 0x504C4754);
    CHECK(code.description().compare(error.message()) == 0);
  });
}

TEST_CASE("the error of a call compares with an ID and gives it back")
{
  polyglot::decoder decoder{number_frame{}, [](const auto&) { FAIL("an incomplete frame was delivered"); }};
  const std::array<std::uint8_t, 1> input{2};
  const auto result = decoder.process(input);
  REQUIRE(!result);
  CHECK(result.error() == id::frame_not_ready);
  CHECK(result.error().value() == id::frame_not_ready);
}

TEST_CASE("the errors of all calls become common codes")
{
  polyglot::decoder decoder{number_frame{}, [](const auto&) { FAIL("an invalid frame was delivered"); }};
  const auto parsed = decoder.process(ascii_bytes("xy"));
  REQUIRE(!parsed);
  check_code(parsed.error(), id::field_invalid_start);

  polyglot::encoder encoder{number_frame{}, [](auto& data) { return data.fill(polyglot::set<1>(7)); }};
  std::array<std::uint8_t, 1> output{};
  const auto written = encoder.process(output);
  REQUIRE(!written);
  check_code(written.error(), id::codec_value_out_of_range);

  std::size_t calls = 0;
  polyglot::decoder text_decoder{text_frame{}, [&](const auto& data)
  {
    ++calls;
    std::array<char, 1> room{};
    const auto text = data.template get<1>(room);
    REQUIRE(!text);
    check_code(text.error(), id::codec_value_out_of_range);
  }};
  CHECK(text_decoder.process(ascii_bytes("ab\n")) == 3);
  CHECK(calls == 1);
}
