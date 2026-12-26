#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <cmath>
#include <algorithm>
#include <charconv>
#include <span>
#include <expected>
#include <system_error>

#include <polyglot/error.hpp>
#include <polyglot/codec/ascii_zeros.hpp>


namespace polyglot::codec::ascii
{
  // Width is the smallest number of bytes to write: a shorter number gets zeros after its sign, but `inf` and `nan` do not.
  template<typename T, std::chars_format Format = std::chars_format::general, int Precision = 6, std::size_t Width = 1>
  struct floating_point
  {
    static_assert(std::is_same_v<T, float> || std::is_same_v<T, double>, "Codec ascii::floating_point: type must be float or double");
    static_assert(Format == std::chars_format::general || Format == std::chars_format::fixed || Format == std::chars_format::scientific, "Codec ascii::floating_point: format must be general, fixed, or scientific");
    static_assert(Precision >= 0, "Codec ascii::floating_point: precision must be nonnegative");
    static_assert(Width > 0, "Codec ascii::floating_point: width must be positive");

    using value_type = T;

    static constexpr bool accepts_size(std::size_t size) noexcept { return size >= Width; }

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

    std::expected<std::size_t, err::id> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      char* first = reinterpret_cast<char*>(bytes.data());
      char* last = reinterpret_cast<char*>(first + bytes.size());
      const auto result = std::to_chars(first, last, value, Format, Precision);
      if (result.ec != std::errc{})
        return std::unexpected(err::id::codec_value_out_of_range);

      const std::size_t size = static_cast<std::size_t>(result.ptr - first);
      if (!std::isfinite(value))
        return size;

      return detail::fill_zeros<Width>(bytes, size);
    }
  };
}
