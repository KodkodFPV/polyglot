#include <catch2/catch_test_macros.hpp>

#include <polyglot/writer.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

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

TEST_CASE("writer returns the bytes of its frame in the output")
{
  const std::array<std::uint8_t, 2> value{0x41, 0x42};
  polyglot::writer writer{marked_frame{}, [&](auto& data) { return data.fill(set<1>(value)); }};

  std::array<std::uint8_t, 6> output{};
  const auto frame = writer.process(output);

  REQUIRE(frame);
  CHECK(std::ranges::equal(*frame, std::array<std::uint8_t, 4>{2, 0x41, 0x42, 3}));
  CHECK(frame->data() == output.data());
}

TEST_CASE("writer puts several frames into one output")
{
  std::uint8_t value = 0;
  polyglot::writer writer{byte_frame{}, [&](auto& data) { return data.fill(set<1>(value)); }};

  std::array<std::uint8_t, 2> output{};
  value = 7;
  const auto first = writer.process(output);
  REQUIRE(first);

  value = 8;
  const auto second = writer.process(std::span{output}.subspan(first->size()));
  REQUIRE(second);

  CHECK(output == std::array<std::uint8_t, 2>{7, 8});
  CHECK((first->size() == 1 && first->front() == 7));
}

TEST_CASE("writer calls its callback for every frame")
{
  std::uint8_t counter = 4;
  std::size_t calls = 0;
  polyglot::writer writer{byte_frame{}, [&](polyglot::frame_builder<byte_frame>& data)
  {
    ++calls;
    return data.fill(set<1>(counter++));
  }};

  std::array<std::uint8_t, 2> output{};
  CHECK(writer.process(std::span{output}.first(1)));
  CHECK(writer.process(std::span{output}.last(1)));
  CHECK(output == std::array<std::uint8_t, 2>{4, 5});
  CHECK(calls == 2);
}

TEST_CASE("writer returns an error of its callback")
{
  using result_type = std::expected<std::span<const std::uint8_t>, polyglot::err::id>;

  bool is_ready = false;
  polyglot::writer writer{byte_frame{}, [&](auto& data) -> result_type
  {
    if (!is_ready)
      return std::unexpected(polyglot::err::id::field_omitted);

    return data.fill(set<1>(7));
  }};

  std::array<std::uint8_t, 1> output{};
  const auto refused = writer.process(output);
  REQUIRE(!refused);
  CHECK(refused.error() == polyglot::err::id::field_omitted);
  CHECK(output[0] == 0);

  is_ready = true;
  REQUIRE(writer.process(output));
  CHECK(output[0] == 7);
}

TEST_CASE("writer supports every framing marker and size policy")
{
  using bounded = polyglot::frame<polyglot::start<'<', '<'>, polyglot::field<1, polyglot::bytes<size::to_region_end>>, polyglot::stop<'>'>, polyglot::delimiter<'\r', '\n'>>;
  CHECK(write_text<bounded>([](auto& data) { return data.fill(set<1>(std::array<std::uint8_t, 2>{'a', 'b'})); }) == "<<ab>\r\n");

  using terminated = polyglot::frame<polyglot::field<1, text<size::terminated<'\r', '\n'>>>>;
  CHECK(write_text<terminated>([](auto& data) { return data.fill(set<1>("ab")); }) == "ab\r\n");
  CHECK(write_text<terminated>([](auto& data) { return data.fill(set<1>("")); }) == "\r\n");

  using prefixed = polyglot::frame<polyglot::field<1, text<size::dynamic<2, polyglot::codec::bin::integer_le<std::uint16_t>>>>>;
  CHECK(write_bytes<prefixed>([](auto& data) { return data.fill(set<1>("ab")); }) == byte_vector{2, 0, 'a', 'b'});
  CHECK(write_bytes<prefixed>([](auto& data) { return data.fill(set<1>("")); }) == byte_vector{0, 0});

  using fixed = polyglot::frame<polyglot::field<1, text<size::fixed<4>>>>;
  CHECK(write_bytes<fixed>([](auto& data) { return data.fill(set<1>("ab")); }) == byte_vector{'a', 'b', 0, 0});
  CHECK(write_bytes<fixed>([](auto& data) { return data.fill(set<1>("abcde")); }) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  using matched = polyglot::frame<polyglot::field<1, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "ON">, polyglot::case_str<2, "OFF">>>>;
  CHECK(write_text<matched>([](auto& data) { return data.fill(set<1>(2)); }) == "OFF");
}

TEST_CASE("writer reports a content that its prefix cannot state")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::dynamic<1, u8>>>>;
  auto write = [](std::size_t count) { return write_bytes<frame>([&](auto& data) { return data.fill(set<1>(byte_vector(count, 0x41))); }); };

  REQUIRE(write(255));
  CHECK(write(255)->size() == 256);
  CHECK(write(255)->front() == 255);
  CHECK(write(256) == std::unexpected(polyglot::err::id::field_invalid_length));
  CHECK(write(300) == std::unexpected(polyglot::err::id::field_invalid_length));
}

TEST_CASE("writer needs a value only until fill returns")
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

TEST_CASE("writer needs exactly the room of its frame")
{
  using frame = polyglot::frame<polyglot::start<2>, polyglot::field<1, polyglot::bytes<size::dynamic<1, u8>>>, polyglot::field<2, polyglot::value<std::uint16_t, size::to_region_end, polyglot::codec::ascii::decimal<std::uint16_t>>>, polyglot::stop<3>>;
  auto write = [](std::size_t room) { return write_bytes<frame>([](auto& data) { return data.fill(set<1>(std::array<std::uint8_t, 2>{0x41, 0x42}), set<2>(42)); }, room); };

  CHECK(write(7) == byte_vector{2, 2, 0x41, 0x42, '4', '2', 3});
  for (std::size_t room = 0; room < 7; ++room)
    CHECK(write(room) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("writer returns the error of a field")
{
  using text_frame = polyglot::frame<polyglot::field<1, text<size::terminated<'\n'>>>>;
  CHECK(write_text<text_frame>([](auto& data) { return data.fill(set<1>("a\x80")); }) == std::unexpected(polyglot::err::id::codec_invalid_character));

  using enum_frame = polyglot::frame<polyglot::field<1, polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 'A'>>>>;
  CHECK(write_text<enum_frame>([](auto& data) { return data.fill(set<1>(1)); }) == "A");
  CHECK(write_text<enum_frame>([](auto& data) { return data.fill(set<1>(2)); }) == std::unexpected(polyglot::err::id::field_invalid_enum));

  using bytes_frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::fixed<2>>>>;
  CHECK(write_bytes<bytes_frame>([](auto& data) { return data.fill(set<1>(std::array<std::uint8_t, 1>{1})); }) == std::unexpected(polyglot::err::id::field_invalid_size));

  // The first error is returned, although the second field fails as well.
  using two_fields = polyglot::frame<polyglot::field<1, text<size::terminated<'\n'>>>, polyglot::field<2, byte>>;
  CHECK(write_text<two_fields>([](auto& data) { return data.fill(set<2>(1000), set<1>("\x80")); }) == std::unexpected(polyglot::err::id::codec_invalid_character));
}

TEST_CASE("writer stays usable after an error")
{
  int value = 0;
  polyglot::writer writer{byte_frame{}, [&](auto& data) { return data.fill(set<1>(value)); }};
  std::array<std::uint8_t, 1> output{};

  value = 1000;
  CHECK(!writer.process(output));

  value = 5;
  REQUIRE(writer.process(output));
  CHECK(output[0] == 5);
}
