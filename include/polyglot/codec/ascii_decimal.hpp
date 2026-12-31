#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <algorithm>
#include <charconv>
#include <span>
#include <optional>
#include <expected>
#include <system_error>

#include <polyglot/codec/error.hpp>
#include <polyglot/codec/ascii_zeros.hpp>


//! Codecs for numbers and texts in ASCII. They accept zero bytes behind the value as padding.
namespace polyglot::codec::ascii
{
  //! @addtogroup codecs
  //! @{

  /**
   * Converts an integer to decimal digits, such as `-42`.
   *
   * `ascii::decimal<std::uint16_t, 5>` writes 42 as `00042`.
   *
   * @tparam T      An integer of at most 64 bits, but not `bool`.
   * @tparam Width  The smallest number of characters that are written. A shorter number gets zeros behind its sign.
   */
  template<typename T, std::size_t Width = 1>
  struct decimal
  {
    static_assert(std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= 8, "Codec ascii::decimal: type must be a non-bool integer of at most 64 bits");
    static_assert(Width > 0, "Codec ascii::decimal: width must be positive");

    using value_type = T;

    //! Is a field of this fixed size wide enough? Decoding does not test it.
    static constexpr bool accepts_size(std::size_t size) noexcept { return size >= Width; }

    //! The largest value that this number of bytes can hold.
    static constexpr T max_value(std::size_t size) noexcept
    {
      constexpr T limit = std::numeric_limits<T>::max();
      T value{};

      for (std::size_t digit = 0; digit < size && value != limit; ++digit)
        value = value > (limit - 9) / 10 ? limit : static_cast<T>(value * 10 + 9);

      return value;
    }

    //! Returns the error of bytes that are no such number, or nothing.
    static constexpr std::optional<codec_error> is_valid(std::span<const std::uint8_t> bytes)
    {
      if (bytes.empty())
        return err::codec::invalid_format;

      if constexpr (std::is_signed_v<T>)
      {
        if (bytes.front() == '-')
          bytes = bytes.subspan(1);

        if (bytes.empty() || bytes.front() == 0x00)
          return err::codec::invalid_format;
      }

      bool has_digit = false;
      bool padding = false;

      for (std::uint8_t byte : bytes)
      {
        if (byte == 0x00)
          padding = true;
        else if (padding || byte < '0' || byte > '9')
          return err::codec::invalid_character;
        else
          has_digit = true;
      }

      if (has_digit)
        return std::nullopt;

      return err::codec::invalid_format;
    }

    //! Returns the value of the bytes.
    constexpr std::expected<T, codec_error> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      auto invalid = is_valid(bytes);
      if (invalid)
        return std::unexpected(*invalid);

      const auto zero = std::find(bytes.begin(), bytes.end(), std::uint8_t{0});
      const auto digits = bytes.subspan(0, static_cast<std::size_t>(zero - bytes.begin()));
      const char* first = reinterpret_cast<const char*>(digits.data());
      const char* last = first + digits.size();
      T value{};

      const auto result = std::from_chars(first, last, value, 10);
      if (result.ec == std::errc::invalid_argument || result.ptr != last)
        return std::unexpected(err::codec::invalid_format);
      if (result.ec == std::errc::result_out_of_range)
        return std::unexpected(err::codec::value_out_of_range);

      return value;
    }

    //! Writes the value at the start of the output, and returns the number of bytes.
    constexpr std::expected<std::size_t, codec_error> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      char* first = reinterpret_cast<char*>(bytes.data());
      char* last = reinterpret_cast<char*>(first + bytes.size());
      const auto result = std::to_chars(first, last, value, 10);
      if (result.ec == std::errc::value_too_large)
        return std::unexpected(err::codec::output_buffer_too_small);

      return detail::fill_zeros<Width>(bytes, static_cast<std::size_t>(result.ptr - first));
    }
  };

  //! @}
}
