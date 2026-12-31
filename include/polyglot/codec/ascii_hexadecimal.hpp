#pragma once

#include <cstdint>
#include <cstddef>
#include <bit>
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


namespace polyglot::codec::ascii
{
  //! @addtogroup codecs
  //! @{

  //! The settings of ascii::hexadecimal.
  namespace hex
  {
    //! What stands before the digits.
    enum class prefix : std::uint8_t
    {
      none,  //!< No prefix.
      lower, //!< The prefix `0x`.
      upper, //!< The prefix `0X`.
    };

    //! The letters of the digits from ten to fifteen.
    enum class letter_case : std::uint8_t
    {
      lower, //!< `a` to `f`.
      upper, //!< `A` to `F`.
      mixed, //!< Reads both, and writes `a` to `f`.
    };
  }

  /**
   * Converts an integer to hexadecimal digits, such as `-0x2A`.
   *
   * `ascii::hexadecimal<std::uint8_t, ascii::hex::prefix::none, ascii::hex::letter_case::upper, 2>` writes 10 as `0A`.
   *
   * @tparam T           An integer of at most 64 bits, but not `bool`.
   * @tparam Prefix      What stands before the digits, for reading and for writing.
   * @tparam LetterCase  The letters of the digits, for reading and for writing.
   * @tparam Width       The smallest number of characters that are written. A shorter number gets zeros behind its sign and prefix.
   */
  template<typename T, hex::prefix Prefix = hex::prefix::none, hex::letter_case LetterCase = hex::letter_case::upper, std::size_t Width = 1>
  struct hexadecimal
  {
    static_assert(std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= 8, "Codec ascii::hexadecimal: type must be a non-bool integer of at most 64 bits");
    static_assert(Width > 0, "Codec ascii::hexadecimal: width must be positive");

    using value_type = T;
    using unsigned_type = std::make_unsigned_t<T>;
    static constexpr std::size_t prefix_size = Prefix == hex::prefix::none ? 0 : 2;

    //! Is a field of this fixed size wide enough? Decoding does not test it.
    static constexpr bool accepts_size(std::size_t size) noexcept { return size >= std::max(Width, prefix_size + 1); }

    //! The largest value that this number of bytes can hold.
    static constexpr T max_value(std::size_t size) noexcept
    {
      constexpr std::size_t width = 2 * sizeof(T);

      if (size <= prefix_size)
        return 0;

      const auto digits = size - prefix_size;

      return digits >= width ? std::numeric_limits<T>::max() : static_cast<T>((std::uint64_t{1} << (4 * digits)) - 1);
    }

    //! Returns the error of bytes that are no such number, or nothing.
    static constexpr std::optional<codec_error> is_valid(std::span<const std::uint8_t> bytes) noexcept
    {
      if constexpr (std::is_signed_v<T>)
        if (!bytes.empty() && bytes.front() == '-')
          bytes = bytes.subspan(1);

      if constexpr (Prefix != hex::prefix::none)
      {
        constexpr auto prefix_letter = Prefix == hex::prefix::lower ? 'x' : 'X';
        if (bytes.size() < prefix_size || bytes[0] != '0' || bytes[1] != prefix_letter)
          return err::codec::invalid_format;
        bytes = bytes.subspan(prefix_size);
      }

      bool has_digit = false;
      bool padding = false;

      for (auto byte : bytes)
      {
        if (byte == 0x00)
        {
          padding = true;
          continue;
        }

        bool valid = byte >= '0' && byte <= '9';
        if constexpr (LetterCase != hex::letter_case::upper)
          valid = valid || (byte >= 'a' && byte <= 'f');
        if constexpr (LetterCase != hex::letter_case::lower)
          valid = valid || (byte >= 'A' && byte <= 'F');
        if (padding || !valid)
          return err::codec::invalid_character;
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

      const bool negative = std::is_signed_v<T> && bytes.front() == '-';
      bytes = bytes.subspan(prefix_size + (negative ? 1 : 0));

      const char* first = reinterpret_cast<const char*>(bytes.data());
      const char* last = std::find(first, first + bytes.size(), '\0');
      unsigned_type magnitude{};

      const auto result = std::from_chars(first, last, magnitude, 16);
      if (result.ec == std::errc::result_out_of_range)
        return std::unexpected(err::codec::value_out_of_range);

      const auto limit = static_cast<unsigned_type>(std::numeric_limits<T>::max()) + (negative ? 1u : 0u);
      if (magnitude > limit)
        return std::unexpected(err::codec::value_out_of_range);

      return static_cast<T>(negative ? unsigned_type{} - magnitude : magnitude);
    }

    //! Writes the value at the start of the output, and returns the number of bytes.
    constexpr std::expected<std::size_t, codec_error> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      auto magnitude = static_cast<unsigned_type>(value);
      bool negative = false;
      if constexpr (std::is_signed_v<T>)
      {
        negative = value < 0;
        if (negative)
          magnitude = static_cast<unsigned_type>(unsigned_type{} - magnitude);
      }

      const std::size_t digits = std::max<std::size_t>(1, (static_cast<std::size_t>(std::bit_width(magnitude)) + 3) / 4);
      const std::size_t digits_start = prefix_size + (negative ? 1 : 0);
      const std::size_t size = digits_start + digits;
      if (bytes.size() < std::max(Width, size))
        return std::unexpected(err::codec::output_buffer_too_small);

      if (negative)
        bytes.front() = '-';

      if constexpr (Prefix != hex::prefix::none)
      {
        bytes[digits_start - 2] = '0';
        bytes[digits_start - 1] = Prefix == hex::prefix::lower ? 'x' : 'X';
      }

      char* first = reinterpret_cast<char*>(bytes.data()) + digits_start;
      std::to_chars(first, first + digits, magnitude, 16);

      if constexpr (LetterCase == hex::letter_case::upper)
      {
        for (char* p = first; p != first + digits; ++p)
          if (*p >= 'a' && *p <= 'f')
            *p = static_cast<char>(*p - 'a' + 'A');
      }

      return detail::fill_zeros<Width, prefix_size>(bytes, size);
    }
  };

  //! @}
}
