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

#include <polyglot/codec/error.hpp>
#include <polyglot/codec/ascii_zeros.hpp>


namespace polyglot::codec::ascii
{
  //! @addtogroup codecs
  //! @{

  /**
   * Converts a floating-point number to text, as `std::to_chars` and `std::from_chars` do.
   *
   * `ascii::floating_point<float, std::chars_format::fixed, 1>` writes 21.54 as `21.5`.
   *
   * @tparam T          `float` or `double`.
   * @tparam Format     `general`, `fixed`, or `scientific`, for reading and for writing.
   * @tparam Precision  The precision of `std::to_chars`. It may round the number.
   * @tparam Width      The smallest number of characters that are written. A shorter number gets zeros behind its sign, but `inf` and `nan` do not.
   */
  template<typename T, std::chars_format Format = std::chars_format::general, int Precision = 6, std::size_t Width = 1>
  struct floating_point
  {
    static_assert(std::is_same_v<T, float> || std::is_same_v<T, double>, "Codec ascii::floating_point: type must be float or double");
    static_assert(Format == std::chars_format::general || Format == std::chars_format::fixed || Format == std::chars_format::scientific, "Codec ascii::floating_point: format must be general, fixed, or scientific");
    static_assert(Precision >= 0, "Codec ascii::floating_point: precision must be nonnegative");
    static_assert(Width > 0, "Codec ascii::floating_point: width must be positive");

    using value_type = T;

    //! Is a field of this fixed size wide enough? Decoding does not test it.
    static constexpr bool accepts_size(std::size_t size) noexcept { return size >= Width; }

    //! Returns the value of the bytes.
    std::expected<T, codec_error> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      const auto zero = std::find(bytes.begin(), bytes.end(), std::uint8_t{0});
      const std::size_t text_size = static_cast<std::size_t>(zero - bytes.begin());
      if (text_size == 0)
        return std::unexpected(err::codec::invalid_format);
      if (std::find_if(zero, bytes.end(), [](std::uint8_t byte) { return byte != 0; }) != bytes.end())
        return std::unexpected(err::codec::invalid_character);

      const char* first = reinterpret_cast<const char*>(bytes.data());
      const char* last = first + text_size;
      if (text_size == 1 && *first == '-')
        return std::unexpected(err::codec::invalid_format);

      T value{};
      const auto result = std::from_chars(first, last, value, Format);
      if (result.ec == std::errc::result_out_of_range)
        return std::unexpected(err::codec::value_out_of_range);
      if (result.ec != std::errc{} || result.ptr != last)
        return std::unexpected(err::codec::invalid_character);
      return value;
    }

    //! Writes the value at the start of the output, and returns the number of bytes.
    std::expected<std::size_t, codec_error> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      char* first = reinterpret_cast<char*>(bytes.data());
      char* last = reinterpret_cast<char*>(first + bytes.size());
      const auto result = std::to_chars(first, last, value, Format, Precision);
      if (result.ec != std::errc{})
        return std::unexpected(err::codec::output_buffer_too_small);

      const std::size_t size = static_cast<std::size_t>(result.ptr - first);
      if (!std::isfinite(value))
        return size;

      return detail::fill_zeros<Width>(bytes, size);
    }
  };

  //! @}
}
