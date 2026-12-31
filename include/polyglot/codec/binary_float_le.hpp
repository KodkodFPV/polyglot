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
   * Converts a floating-point number of IEEE 754 to binary bytes, with the least significant byte first.
   *
   * @tparam T  `float` for 4 bytes, or `double` for 8.
   */
  template<typename T>
  struct float_le
  {
    static_assert(std::is_same_v<T, float> || std::is_same_v<T, double>, "Codec bin::float_le: type must be float or double");
    static_assert(std::numeric_limits<T>::is_iec559 &&
                  ((std::is_same_v<T, float> && sizeof(T) == 4) || (std::is_same_v<T, double> && sizeof(T) == 8)),
                  "Codec bin::float_le: type must use IEEE 754 binary32 or binary64 representation");

    using value_type = T;
    using bits_type = std::conditional_t<std::is_same_v<T, float>, std::uint32_t, std::uint64_t>;
    static constexpr std::size_t encoded_size = sizeof(T);

    //! Does the codec accept this number of bytes?
    static constexpr bool accepts_size(std::size_t size) noexcept
    {
      return size == sizeof(T);
    }

    //! Returns the value of the bytes.
    constexpr std::expected<T, codec_error> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      if (!accepts_size(bytes.size()))
        return std::unexpected(err::codec::invalid_size);

      bits_type bits{};
      for (std::size_t i = 0; i < bytes.size(); ++i)
        bits |= static_cast<bits_type>(bytes[i]) << (i * 8);

      return std::bit_cast<T>(bits);
    }

    //! Writes the value over the whole output, and returns its size.
    constexpr std::expected<std::size_t, codec_error> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      if (!accepts_size(bytes.size()))
        return std::unexpected(err::codec::invalid_size);

      const auto bits = std::bit_cast<bits_type>(value);
      for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = static_cast<std::uint8_t>(bits >> (i * 8));

      return bytes.size();
    }
  };

  //! @}
}
