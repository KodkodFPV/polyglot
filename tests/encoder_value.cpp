#include <catch2/catch_test_macros.hpp>

#include <polyglot/encoder.hpp>
#include <polyglot/codec/binary_float_be.hpp>
#include <polyglot/codec/binary_integer_be.hpp>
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
#include <string>
#include <vector>

namespace size = polyglot::size;
using polyglot::set;

using byte_vector = std::vector<std::uint8_t>;

namespace
{
  // A text codec that fills its field with spaces. With a size, it also states how many bytes it writes in an open field.
  template<std::size_t... EncodedSize>
  struct padded_text;

  template<>
  struct padded_text<>
  {
    using value_type = std::string_view;

    static constexpr bool accepts_size(std::size_t) noexcept { return true; }

    std::expected<std::string_view, polyglot::err::id> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      const std::string_view text{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
      return text.substr(0, text.find_last_not_of(' ') + 1);
    }

    std::expected<std::size_t, polyglot::err::id> encode(std::string_view value, std::span<std::uint8_t> output) const noexcept
    {
      if (value.size() > output.size())
        return std::unexpected(polyglot::err::id::codec_value_out_of_range);

      std::ranges::fill(output, std::uint8_t{' '});
      std::ranges::copy(value, output.begin());

      return output.size();
    }
  };

  template<std::size_t EncodedSize>
  struct padded_text<EncodedSize> : padded_text<>
  {
    static constexpr std::size_t encoded_size = EncodedSize;
  };

  template<typename T>
  using decimal_frame = polyglot::frame<polyglot::field<1, polyglot::value<T, size::terminated<';'>, polyglot::codec::ascii::decimal<T>>>>;
}

TEST_CASE("encoder accepts integers of another type")
{
  auto write = []<typename T>(T value) { return write_text<decimal_frame<std::uint16_t>>([&](auto& data) { return data.fill(set<1>(value)); }); };

  CHECK(write(42) == "42;");
  CHECK(write(std::int8_t{42}) == "42;");
  CHECK(write(65535ULL) == "65535;");
  CHECK(write(std::uint16_t{7}) == "7;");
}

TEST_CASE("encoder rejects an integer that its field cannot hold")
{
  auto write = []<typename T>(T value) { return write_text<decimal_frame<std::uint16_t>>([&](auto& data) { return data.fill(set<1>(value)); }); };

  CHECK(write(70000) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(write(65536LL) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(write(-1) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  CHECK(write_text<decimal_frame<std::int8_t>>([](auto& data) { return data.fill(set<1>(-128)); }) == "-128;");
  CHECK(write_text<decimal_frame<std::int8_t>>([](auto& data) { return data.fill(set<1>(128U)); }) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("encoder accepts characters by their number")
{
  using byte_frame = polyglot::frame<polyglot::field<1, polyglot::value<std::uint8_t, size::fixed<1>, polyglot::codec::bin::integer_be<std::uint8_t>>>>;
  auto write = []<typename T>(T value) { return write_bytes<byte_frame>([&](auto& data) { return data.fill(set<1>(value)); }); };

  CHECK(write('#') == byte_vector{0x23});
  CHECK(write(u8'#') == byte_vector{0x23});
  CHECK(write(L'#') == byte_vector{0x23});
  CHECK(write(U'\u00E9') == byte_vector{0xE9});
  CHECK(write(U'\u0416') == std::unexpected(polyglot::err::id::codec_value_out_of_range));
  CHECK(write_text<decimal_frame<std::uint16_t>>([](auto& data) { return data.fill(set<1>('#')); }) == "35;");

  // The field may hold a character as well.
  using letter_frame = polyglot::frame<polyglot::field<1, polyglot::enumeration<char, size::fixed<1>, polyglot::case_byte<'A', 'A'>, polyglot::case_byte<'B', 'B'>>>>;
  CHECK(write_text<letter_frame>([](auto& data) { return data.fill(set<1>('B')); }) == "B");
  CHECK(write_text<letter_frame>([](auto& data) { return data.fill(set<1>(66)); }) == "B");
  CHECK(write_text<letter_frame>([](auto& data) { return data.fill(set<1>(1000)); }) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("encoder accepts every source of a text")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::value<std::string_view, size::terminated<'\n'>, polyglot::codec::ascii::text>>>;
  auto write = [](const auto& value) { return write_text<frame>([&](auto& data) { return data.fill(set<1>(value)); }); };

  CHECK(write("home") == "home\n");
  CHECK(write(std::string{"home"}) == "home\n");
  CHECK(write(std::string_view{"home"}) == "home\n");
  CHECK(write_text<frame>([](auto& data) { return data.fill(set<1>(std::string{"a temporary text that is too long to stay in the string"})); }) == "a temporary text that is too long to stay in the string\n");
}

TEST_CASE("encoder accepts every contiguous source of bytes")
{
  using frame = polyglot::frame<polyglot::field<1, polyglot::bytes<size::fixed<2>>>>;
  auto write = [](auto&& value) { return write_bytes<frame>([&](auto& data) { return data.fill(set<1>(value)); }); };

  std::array<std::uint8_t, 2> array{1, 2};
  CHECK(write(array) == byte_vector{1, 2});
  CHECK(write(std::span{array}) == byte_vector{1, 2});
  CHECK(write(byte_vector{1, 2}) == byte_vector{1, 2});
}

TEST_CASE("encoder accepts floating-point and enumeration values")
{
  using float_frame = polyglot::frame<polyglot::field<1, polyglot::value<float, size::fixed<4>, polyglot::codec::bin::float_be<float>>>>;
  CHECK(write_bytes<float_frame>([](auto& data) { return data.fill(set<1>(1.5F)); }) == byte_vector{0x3F, 0xC0, 0, 0});

  enum class state { off, on };
  using enum_frame = polyglot::frame<polyglot::field<state::on, polyglot::enumeration<state, size::fixed<3>, polyglot::case_str<state::off, "OFF">, polyglot::case_str<state::on, "ON">>>>;
  CHECK(write_bytes<enum_frame>([](auto& data) { return data.fill(set<state::on>(state::on)); }) == byte_vector{'O', 'N', 0});
}

TEST_CASE("encoder gives a text codec the width of its field")
{
  auto write = []<typename Codec, std::size_t N>()
  {
    using element = polyglot::value<std::string_view, size::fixed<N>, Codec>;
    const auto frame = write_text<polyglot::frame<polyglot::field<1, element>>>([](auto& data) { return data.fill(set<1>("ab")); });

    // The frame holds just what the field itself writes.
    std::array<std::uint8_t, 16> output{};
    REQUIRE(element::encode("ab", output) == N);
    CHECK(frame == std::string(output.begin(), output.begin() + N));

    return frame;
  };

  CHECK(write.operator()<padded_text<>, 4>() == "ab  ");
  CHECK(write.operator()<padded_text<8>, 4>() == "ab  ");
  CHECK(write.operator()<padded_text<4>, 8>() == "ab      ");

  // A field tests its room before the characters.
  using narrow = polyglot::frame<polyglot::field<1, polyglot::value<std::string_view, size::fixed<2>, polyglot::codec::ascii::text>>>;
  CHECK(write_text<narrow>([](auto& data) { return data.fill(set<1>("abc\x80")); }) == std::unexpected(polyglot::err::id::codec_value_out_of_range));
}

TEST_CASE("encoder gives a binary value the width of its field")
{
  using narrow = polyglot::frame<polyglot::field<1, polyglot::value<std::uint32_t, size::fixed<3>, polyglot::codec::bin::integer_be<std::uint32_t>>>>;
  CHECK(write_bytes<narrow>([](auto& data) { return data.fill(set<1>(258)); }) == byte_vector{0, 1, 2});
  CHECK(write_bytes<narrow>([](auto& data) { return data.fill(set<1>(0x01000000)); }) == std::unexpected(polyglot::err::id::codec_value_out_of_range));

  using open = polyglot::frame<polyglot::field<1, polyglot::value<std::uint32_t, size::implicit, polyglot::codec::bin::integer_be<std::uint32_t>>>, polyglot::stop<3>>;
  CHECK(write_bytes<open>([](auto& data) { return data.fill(set<1>(258)); }) == byte_vector{0, 0, 1, 2, 3});
}
