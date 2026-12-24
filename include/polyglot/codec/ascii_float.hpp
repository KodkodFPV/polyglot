#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <algorithm>
#include <charconv>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::codec::ascii
{
  template<typename T, std::chars_format Format = std::chars_format::general, int Precision = 6>
  struct floating_point
  {
    static_assert(std::is_same_v<T, float> || std::is_same_v<T, double>, "Codec ascii::floating_point: type must be float or double");
    static_assert(Format == std::chars_format::general || Format == std::chars_format::fixed || Format == std::chars_format::scientific, "Codec ascii::floating_point: format must be general, fixed, or scientific");
    static_assert(Precision >= 0, "Codec ascii::floating_point: precision must be nonnegative");

    using value_type = T;

    static constexpr bool accepts_size(std::size_t) noexcept { return true; }

    std::expected<T, err::id> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      const auto zero = std::find(bytes.begin(), bytes.end(), std::uint8_t{0});
      const std::size_t text_size = static_cast<std::size_t>(zero - bytes.begin());
      if (text_size == 0)
        return std::unexpected(err::id::codec_invalid_format);
      if (std::find_if(zero, bytes.end(), [](std::uint8_t byte) { return byte != 0; }) != bytes.end())
        return std::unexpected(err::id::codec_invalid_character);

      const char* first = reinterpret_cast<const char*>(bytes.data());
      const char* last = first + text_size;
      if (text_size == 1 && *first == '-')
        return std::unexpected(err::id::codec_invalid_format);

      T value{};
      const auto result = std::from_chars(first, last, value, Format);
      if (result.ec == std::errc::result_out_of_range)
        return std::unexpected(err::id::codec_value_out_of_range);
      if (result.ec != std::errc{} || result.ptr != last)
        return std::unexpected(err::id::codec_invalid_character);
      return value;
    }

    std::optional<err::id> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      if (bytes.empty())
        return err::id::codec_invalid_size;

      char* first = reinterpret_cast<char*>(bytes.data());
      char* last = reinterpret_cast<char*>(first + bytes.size());
      const auto result = std::to_chars(first, last, value, Format, Precision);
      if (result.ec != std::errc{})
        return err::id::codec_value_out_of_range;

      std::fill(result.ptr, first + bytes.size(), '\0');

      return std::nullopt;
    }
  };
}
