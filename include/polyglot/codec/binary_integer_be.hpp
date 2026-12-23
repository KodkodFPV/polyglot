#pragma once

#include <cstdint>
#include <cstddef>
#include <bit>
#include <limits>
#include <type_traits>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::codec::bin
{
  template<typename T>
  struct IntegerBE
  {
    static_assert(std::is_same_v<T, std::uint8_t>  || std::is_same_v<T, std::int8_t>  ||
                  std::is_same_v<T, std::uint16_t> || std::is_same_v<T, std::int16_t> ||
                  std::is_same_v<T, std::uint32_t> || std::is_same_v<T, std::int32_t> ||
                  std::is_same_v<T, std::uint64_t> || std::is_same_v<T, std::int64_t>,
                  "Codec bin::IntegerBE: type must be an 8, 16, 32, or 64-bit integer");

    using ValueT = T;

    static constexpr bool accepts_size(std::size_t size) noexcept
    {
      return size >= 1 && size <= sizeof(T);
    }

    static constexpr T max_value(std::size_t size) noexcept
    {
      return static_cast<T>(std::numeric_limits<T>::max() >> (8 * (sizeof(T) - size)));
    }

    constexpr std::expected<T, err::ID> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      if (!accepts_size(bytes.size()))
        return std::unexpected(err::ID::CodecInvalidSize);

      using U = std::make_unsigned_t<T>;
      U bits{};

      for (auto byte : bytes)
        bits = static_cast<U>((bits << 8) | byte);

      if constexpr (std::is_signed_v<T>)
      {
        if (bytes.front() & 0x80)
        {
          for (std::size_t i = bytes.size(); i < sizeof(T); ++i)
            bits |= static_cast<U>(0xFF) << (i * 8);
        }

        return std::bit_cast<T>(bits);
      }
      else
        return static_cast<T>(bits);
    }

    constexpr std::optional<err::ID> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      if (!accepts_size(bytes.size()))
        return err::ID::CodecInvalidSize;

      if (bytes.size() < sizeof(T))
      {
        const auto bit_count = bytes.size() * 8;
        if constexpr (std::is_signed_v<T>)
        {
          const auto limit = std::int64_t{1} << (bit_count - 1);
          if (static_cast<std::int64_t>(value) < -limit || static_cast<std::int64_t>(value) >= limit)
            return err::ID::CodecValueOutOfRange;
        }
        else if (static_cast<std::uint64_t>(value) >= (std::uint64_t{1} << bit_count))
          return err::ID::CodecValueOutOfRange;
      }

      using U = std::make_unsigned_t<T>;
      const auto bits = std::bit_cast<U>(value);

      for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = static_cast<std::uint8_t>(bits >> ((bytes.size() - i - 1) * 8));

      return std::nullopt;
    }
  };
}
