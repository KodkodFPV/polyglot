#pragma once

#include <cstdint>
#include <cstddef>
#include <bit>
#include <limits>
#include <type_traits>
#include <span>
#include <expected>

#include <polyglot/codec/error.hpp>


namespace polyglot::codec::bin
{
  //! @addtogroup codecs
  //! @{

  /**
   * Converts an integer to binary bytes, with the least significant byte first.
   *
   * A field may be narrower than the integer. A signed number then keeps its sign.
   *
   * @tparam T  An integer of 8, 16, 32, or 64 bits, such as `std::uint16_t`.
   */
  template<typename T>
  struct integer_le
  {
    static_assert(std::is_same_v<T, std::uint8_t>  || std::is_same_v<T, std::int8_t>  ||
                  std::is_same_v<T, std::uint16_t> || std::is_same_v<T, std::int16_t> ||
                  std::is_same_v<T, std::uint32_t> || std::is_same_v<T, std::int32_t> ||
                  std::is_same_v<T, std::uint64_t> || std::is_same_v<T, std::int64_t>,
                  "Codec bin::integer_le: type must be an 8, 16, 32, or 64-bit integer");

    using value_type = T;
    static constexpr std::size_t encoded_size = sizeof(T);

    //! Does the codec accept this number of bytes?
    static constexpr bool accepts_size(std::size_t size) noexcept
    {
      return size >= 1 && size <= sizeof(T);
    }

    //! The largest value that this number of bytes can hold.
    static constexpr T max_value(std::size_t size) noexcept
    {
      return static_cast<T>(std::numeric_limits<T>::max() >> (8 * (sizeof(T) - size)));
    }

    //! Returns the value of the bytes.
    constexpr std::expected<T, codec_error> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      if (!accepts_size(bytes.size()))
        return std::unexpected(err::codec::invalid_size);

      using unsigned_type = std::make_unsigned_t<T>;
      unsigned_type bits{};

      for (std::size_t i = 0; i < bytes.size(); ++i)
        bits = static_cast<unsigned_type>(bits | (static_cast<unsigned_type>(bytes[i]) << (i * 8)));

      if constexpr (std::is_signed_v<T>)
      {
        const auto high_byte = bytes.back();

        if (high_byte & 0x80)
        {
          for (std::size_t i = bytes.size(); i < sizeof(T); ++i)
            bits = static_cast<unsigned_type>(bits | (static_cast<unsigned_type>(0xFF) << (i * 8)));
        }

        return std::bit_cast<T>(bits);
      }
      else
        return static_cast<T>(bits);
    }

    //! Writes the value over the whole output, and returns its size.
    constexpr std::expected<std::size_t, codec_error> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      if (!accepts_size(bytes.size()))
        return std::unexpected(err::codec::invalid_size);

      if (bytes.size() < sizeof(T))
      {
        const auto bit_count = bytes.size() * 8;
        if constexpr (std::is_signed_v<T>)
        {
          const auto limit = std::int64_t{1} << (bit_count - 1);
          if (static_cast<std::int64_t>(value) < -limit || static_cast<std::int64_t>(value) >= limit)
            return std::unexpected(err::codec::value_out_of_range);
        }
        else if (static_cast<std::uint64_t>(value) >= (std::uint64_t{1} << bit_count))
          return std::unexpected(err::codec::value_out_of_range);
      }

      using unsigned_type = std::make_unsigned_t<T>;
      const auto bits = std::bit_cast<unsigned_type>(value);

      for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = static_cast<std::uint8_t>(bits >> (i * 8));

      return bytes.size();
    }
  };

  //! @}
}
