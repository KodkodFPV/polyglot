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

  //! The settings of ascii::binary.
  namespace bin
  {
    //! What stands before the digits.
    enum class prefix : std::uint8_t
    {
      none,  //!< No prefix.
      lower, //!< The prefix `0b`.
      upper, //!< The prefix `0B`.
    };
  }

  /**
   * Converts an integer to binary digits, such as `101`. A negative number is written with every bit of its two's complement.
   *
   * `ascii::binary<std::uint8_t, ascii::bin::prefix::lower>` writes 5 as `0b00000101`.
   *
   * @tparam T       An integer of 8, 16, 32, or 64 bits, such as `std::uint16_t`.
   * @tparam Prefix  What stands before the digits, for reading and for writing.
   * @tparam Width   The smallest number of characters that are written. A shorter number gets zeros behind its prefix.
   */
  template<typename T, bin::prefix Prefix = bin::prefix::none, std::size_t Width = sizeof(T) * 8 + (Prefix == bin::prefix::none ? 0 : 2)>
  struct binary
  {
    static_assert(std::is_same_v<T, std::uint8_t>  || std::is_same_v<T, std::int8_t>  ||
                  std::is_same_v<T, std::uint16_t> || std::is_same_v<T, std::int16_t> ||
                  std::is_same_v<T, std::uint32_t> || std::is_same_v<T, std::int32_t> ||
                  std::is_same_v<T, std::uint64_t> || std::is_same_v<T, std::int64_t>,
                  "Codec ascii::binary: type must be an 8, 16, 32, or 64-bit integer");
    static_assert(Width > 0, "Codec ascii::binary: width must be positive");

    using value_type = T;
    using unsigned_type = std::make_unsigned_t<T>;
    static constexpr std::size_t bit_count = sizeof(T) * 8;
    static constexpr std::size_t prefix_size = Prefix == bin::prefix::none ? 0 : 2;

    //! Is a field of this fixed size wide enough? Decoding does not test it.
    static constexpr bool accepts_size(std::size_t size) noexcept { return size >= std::max(Width, prefix_size + 1); }

    //! The largest value that this number of bytes can hold.
    static constexpr T max_value(std::size_t size) noexcept
    {
      if (size <= prefix_size)
        return 0;

      const auto digits = size - prefix_size;

      return digits >= std::numeric_limits<T>::digits ? std::numeric_limits<T>::max() : static_cast<T>((std::uint64_t{1} << digits) - 1);
    }

    //! Returns the error of bytes that are no such number, or nothing.
    static constexpr std::optional<codec_error> is_valid(std::span<const std::uint8_t> bytes) noexcept
    {
      if constexpr (Prefix != bin::prefix::none)
      {
        constexpr auto prefix_letter = Prefix == bin::prefix::lower ? 'b' : 'B';
        if (bytes.size() < prefix_size || bytes[0] != '0' || bytes[1] != prefix_letter)
          return err::codec::invalid_format;
        bytes = bytes.subspan(prefix_size);
      }

      bool has_digit = false;
      bool padding = false;

      for (auto byte : bytes)
      {
        if (byte == 0x00)
          padding = true;
        else if (padding || (byte != '0' && byte != '1'))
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

      bytes = bytes.subspan(prefix_size);
      const char* first = reinterpret_cast<const char*>(bytes.data());
      const char* last = std::find(first, first + bytes.size(), '\0');
      unsigned_type bits{};

      const auto result = std::from_chars(first, last, bits, 2);
      if (result.ec == std::errc::result_out_of_range)
        return std::unexpected(err::codec::value_out_of_range);

      return std::bit_cast<T>(bits);
    }

    //! Writes the value at the start of the output, and returns the number of bytes.
    constexpr std::expected<std::size_t, codec_error> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      const auto bits = std::bit_cast<unsigned_type>(value);
      const std::size_t digits = std::max<std::size_t>(1, static_cast<std::size_t>(std::bit_width(bits)));
      const std::size_t size = prefix_size + digits;
      if (bytes.size() < std::max(Width, size))
        return std::unexpected(err::codec::output_buffer_too_small);

      if constexpr (Prefix != bin::prefix::none)
      {
        bytes[0] = '0';
        bytes[1] = Prefix == bin::prefix::lower ? 'b' : 'B';
      }

      char* first = reinterpret_cast<char*>(bytes.data()) + prefix_size;
      std::to_chars(first, first + digits, bits, 2);

      return detail::fill_zeros<Width, prefix_size>(bytes, size);
    }
  };

  //! @}
}
