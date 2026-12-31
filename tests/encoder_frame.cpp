#include <catch2/catch_test_macros.hpp>

#include <polyglot/encoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "error_text.hpp"
#include "application_error.hpp"
#include "written.hpp"

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <string_view>
#include <span>
#include <expected>
#include <vector>

namespace size = polyglot::size;
using polyglot::set;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using byte_vector = std::vector<std::uint8_t>;

namespace
{
  template<typename Policy>
  using text = polyglot::value<std::string_view, Policy, polyglot::codec::ascii::text>;

  using byte = polyglot::value<std::uint8_t, size::fixed<1>, u8>;
  using byte_frame = polyglot::frame<polyglot::field<1, byte>>;
  using marked_frame = polyglot::frame<polyglot::start<2>, polyglot::field<1, polyglot::bytes<size::fixed<2>>>, polyglot::stop<3>>;
}

TEST_CASE("encoder returns the bytes of its frame in the output")
{
  const std::array<std::uint8_t, 2> value{0x41, 0x42};
  polyglot::encoder encoder{marked_frame{}, [&](auto& data) { return data.fill(set<1>(value)); }};

  std::array<std::uint8_t, 6> output{};
  const auto frame = encoder.process(output);

  REQUIRE(frame);
  CHECK(std::ranges::equal(*frame, std::array<std::uint8_t, 4>{2, 0x41, 0x42, 3}));
  CHECK(frame->data() == output.data());
}

TEST_CASE("encoder puts several frames into one output")
{
  std::uint8_t value = 0;
  polyglot::encoder encoder{byte_frame{}, [&](auto& data) { return data.fill(set<1>(value)); }};

  std::array<std::uint8_t, 2> output{};
  value = 7;
  const auto first = encoder.process(output);
  REQUIRE(first);

  value = 8;
  const auto second = encoder.process(std::span{output}.subspan(first->size()));
  REQUIRE(second);

  CHECK(output == std::array<std::uint8_t, 2>{7, 8});
  CHECK((first->size() == 1 && first->front() == 7));
}

TEST_CASE("encoder calls its callback for every frame")
{
  std::uint8_t counter = 4;
  std::size_t calls = 0;
  polyglot::encoder encoder{byte_frame{}, [&](polyglot::frame_builder<byte_frame>& data)
  {
    ++calls;
    return data.fill(set<1>(counter++));
  }};

  std::array<std::uint8_t, 2> output{};
  CHECK(encoder.process(std::span{output}.first(1)));
  CHECK(encoder.process(std::span{output}.last(1)));
  CHECK(output == std::array<std::uint8_t, 2>{4, 5});
  CHECK(calls == 2);
}

TEST_CASE("encoder returns an error of its callback")
{
  using result_type = std::expected<std::span<const std::uint8_t>, polyglot::error>;

  bool is_ready = false;
  polyglot::encoder encoder{byte_frame{}, [&](auto& data) -> result_type
  {
    if (!is_ready)
      return std::unexpected(application_error::not_connected);

    return data.fill(set<1>(7));
  }};

  std::array<std::uint8_t, 1> output{};
  const auto refused = encoder.process(output);
  REQUIRE(!refused);
  CHECK(refused.error() == application_error::not_connected);
  CHECK(refused.error().description().compare("not connected") == 0);
  CHECK(output[0] == 0);

  is_ready = true;
  REQUIRE(encoder.process(output));
  CHECK(output[0] == 7);
}

TEST_CASE("encoder supports every framing marker and size policy")
{
  using bounded = polyglot::frame<polyglot::start<'<', '<'>, polyglot::field<1, polyglot::bytes<size::implicit>>, polyglot::stop<'>'>, polyglot::delimiter<'\r', '\n'>>;
  CHECK(write_text<bounded>([](auto& data) { return data.fill(set<1>(std::array<std::uint8_t, 2>{'a', 'b'})); }) == "<<ab>\r\n");

  using terminated = polyglot::frame<polyglot::field<1, text<size::terminated<'\r', '\n'>>>>;
  CHECK(write_text<terminated>([](auto& data) { return data.fill(set<1>("ab")); }) == "ab\r\n");
  CHECK(write_text<terminated>([](auto& data) { return data.fill(set<1>("")); }) == "\r\n");

  using prefixed = polyglot::frame<polyglot::field<1, text<size::dynamic<2, polyglot::codec::bin::integer_le<std::uint16_t>>>>>;
  CHECK(write_bytes<prefixed>([](auto& data) { return data.fill(set<1>("ab")); }) == byte_vector{2, 0, 'a', 'b'});
  CHECK(write_bytes<prefixed>([](auto& data) { return data.fill(set<1>("")); }) == byte_vector{0, 0});

  using fixed = polyglot::frame<polyglot::field<1, text<size::fixed<4>>>>;
  CHECK(write_bytes<fixed>([](auto& data) { return data.fill(set<1>("ab")); }) == byte_vector{'a', 'b', 0, 0});
  CHECK(write_bytes<fixed>([](auto& data) { return data.fill(set<1>("abcde")); }) == std::unexpected(polyglot::err::codec::output_buffer_too_small));

  using matched = polyglot::frame<polyglot::field<1, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "ON">, polyglot::case_str<2, "OFF">>>>;
  CHECK(write_text<matched>([](auto& data) { return data.fill(set<1>(2)); }) == "OFF");
}

TEST_CASE("encoder reports a content that its prefix cannot state")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::dynamic<1, u8>>>>;
  auto write = [](std::size_t count) { return write_bytes<frame>([&](auto& data) { return data.fill(set<1>(byte_vector(count, 0x41))); }); };

  REQUIRE(write(255));
  CHECK(write(255)->size() == 256);
  CHECK(write(255)->front() == 255);
  CHECK(write(256) == std::unexpected(polyglot::err::field::invalid_length));
  CHECK(write(300) == std::unexpected(polyglot::err::field::invalid_length));
}

TEST_CASE("encoder needs a value only until fill returns")
{
  using frame = polyglot::frame<polyglot::field<1, text<size::terminated<';'>>>, polyglot::field<2, byte>>;

  CHECK(write_bytes<frame>([](auto& data)
  {
    std::array<char, 3> local{'a', 'b', 'c'};
    const auto frame = data.fill(set<1>(std::string_view{local.data(), local.size()}), set<2>(9));
    local.fill('x');

    return frame;
  }) == byte_vector{'a', 'b', 'c', ';', 9});
}

TEST_CASE("encoder needs exactly the room of its frame")
{
  using frame = polyglot::frame<polyglot::start<2>, polyglot::field<1, polyglot::bytes<size::dynamic<1, u8>>>, polyglot::field<2, polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>>, polyglot::stop<3>>;
  auto write = [](std::size_t room) { return write_bytes<frame>([](auto& data) { return data.fill(set<1>(std::array<std::uint8_t, 2>{0x41, 0x42}), set<2>(42)); }, room); };

  CHECK(write(7) == byte_vector{2, 2, 0x41, 0x42, '4', '2', 3});
  for (std::size_t room = 0; room < 7; ++room)
    CHECK(lacks_room(write(room)));
}

TEST_CASE("encoder returns the error of a field")
{
  using text_frame = polyglot::frame<polyglot::field<1, text<size::terminated<'\n'>>>>;
  CHECK(write_text<text_frame>([](auto& data) { return data.fill(set<1>("a\x80")); }) == std::unexpected(polyglot::err::codec::invalid_character));

  using enum_frame = polyglot::frame<polyglot::field<1, polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 'A'>>>>;
  CHECK(write_text<enum_frame>([](auto& data) { return data.fill(set<1>(1)); }) == "A");
  CHECK(write_text<enum_frame>([](auto& data) { return data.fill(set<1>(2)); }) == std::unexpected(polyglot::err::field::invalid_enum));

  using bytes_frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::fixed<2>>>>;
  CHECK(write_bytes<bytes_frame>([](auto& data) { return data.fill(set<1>(std::array<std::uint8_t, 1>{1})); }) == std::unexpected(polyglot::err::field::invalid_size));

  // The first error is returned, although the second field fails as well.
  using two_fields = polyglot::frame<polyglot::field<1, text<size::terminated<'\n'>>>, polyglot::field<2, byte>>;
  CHECK(write_text<two_fields>([](auto& data) { return data.fill(set<2>(1000), set<1>("\x80")); }) == std::unexpected(polyglot::err::codec::invalid_character));
}

TEST_CASE("encoder stays usable after an error")
{
  int value = 0;
  polyglot::encoder encoder{byte_frame{}, [&](auto& data) { return data.fill(set<1>(value)); }};
  std::array<std::uint8_t, 1> output{};

  value = 1000;
  CHECK(!encoder.process(output));

  value = 5;
  REQUIRE(encoder.process(output));
  CHECK(output[0] == 5);
}
