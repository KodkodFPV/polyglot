#pragma once

#include <cstdint>
#include <cstddef>
#include <bit>
#include <type_traits>
#include <algorithm>
#include <ranges>
#include <charconv>
#include <span>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::codec::ascii
{
  namespace bin
  {
    enum class prefix : std::uint8_t
    {
      none,
      lower,
      upper,
    };
  }

  template<typename T, bin::prefix Prefix = bin::prefix::none>
  struct binary
  {
    static_assert(std::is_same_v<T, std::uint8_t>  || std::is_same_v<T, std::int8_t>  ||
                  std::is_same_v<T, std::uint16_t> || std::is_same_v<T, std::int16_t> ||
                  std::is_same_v<T, std::uint32_t> || std::is_same_v<T, std::int32_t> ||
                  std::is_same_v<T, std::uint64_t> || std::is_same_v<T, std::int64_t>,
                  "Codec ascii::binary: type must be an 8, 16, 32, or 64-bit integer");

    using value_type = T;
    using unsigned_type = std::make_unsigned_t<T>;
    static constexpr std::size_t bit_count = sizeof(T) * 8;

    static constexpr bool accepts_size(std::size_t size) noexcept
    {
      if constexpr (Prefix == bin::prefix::none)
        return size == bit_count;
      else if constexpr ((Prefix == bin::prefix::lower) || (Prefix == bin::prefix::upper))
        return size == (bit_count + 2);
      else
        return false;
    }

    static constexpr std::expected<std::uint8_t, err::id> is_valid(std::span<const std::uint8_t> bytes)
    {
      if (!accepts_size(bytes.size()))
        return std::unexpected(err::id::codec_invalid_size);

      std::uint8_t offset{0};

      if constexpr (Prefix == bin::prefix::lower)
      {
        if ((bytes[0] == '0') && (bytes[1] == 'b'))
        {
          bytes = bytes.subspan(2);
          offset = 2;
        }
        else
        {
          return std::unexpected(err::id::codec_invalid_format);
        }
      }
      else if constexpr (Prefix == bin::prefix::upper)
      {
        if ((bytes[0] == '0') && (bytes[1] == 'B'))
        {
          bytes = bytes.subspan(2);
          offset = 2;
        }
        else
        {
          return std::unexpected(err::id::codec_invalid_format);
        }
      }

      for (auto byte : bytes)
        if ((byte != '0') && (byte != '1'))
          return std::unexpected(err::id::codec_invalid_character);

      return offset;
    }

    constexpr std::expected<T, err::id> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      if (!accepts_size(bytes.size()))
        return std::unexpected(err::id::codec_invalid_size);

      auto offset = is_valid(bytes);
      if (!offset)
        return std::unexpected(offset.error());
      bytes = bytes.subspan(*offset);

      const char* first = reinterpret_cast<const char*>(bytes.data());
      const char* last = first + bit_count;
      unsigned_type bits{};

      const auto result = std::from_chars(first, last, bits, 2);
      if (result.ec == std::errc::result_out_of_range)
        return std::unexpected(err::id::codec_value_out_of_range);

      return std::bit_cast<T>(bits);
    }

    constexpr std::expected<std::size_t, err::id> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      constexpr std::size_t text_size = bit_count + (Prefix == bin::prefix::none ? 0 : 2);
      if (bytes.size() < text_size)
        return std::unexpected(err::id::codec_value_out_of_range);

      if constexpr (Prefix == bin::prefix::lower)
      {
        bytes[0] = '0';
        bytes[1] = 'b';
        bytes = bytes.subspan(2);
      }
      else if constexpr (Prefix == bin::prefix::upper)
      {
        bytes[0] = '0';
        bytes[1] = 'B';
        bytes = bytes.subspan(2);
      }

      char* first = reinterpret_cast<char*>(bytes.data());
      char* last = reinterpret_cast<char*>(first + bit_count);
      const auto result = std::to_chars(first, last, std::bit_cast<unsigned_type>(value), 2);
      if (result.ec != std::errc{})
        return std::unexpected(err::id::codec_value_out_of_range);

      const std::size_t written = static_cast<std::size_t>(result.ptr - first);
      const std::size_t padding = bit_count - written;
      if (padding != 0)
        std::copy_backward(first, result.ptr, first + bit_count);
      std::fill_n(first, padding, '0');

      return text_size;
    }
  };
}
