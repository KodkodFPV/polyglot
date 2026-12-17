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
  struct FloatLE
  {
    static_assert(std::is_same_v<T, float> || std::is_same_v<T, double>, "Codec bin::FloatLE: type must be float or double");
    static_assert(std::numeric_limits<T>::is_iec559 &&
                  ((std::is_same_v<T, float> && sizeof(T) == 4) || (std::is_same_v<T, double> && sizeof(T) == 8)),
                  "Codec bin::FloatLE: type must use IEEE 754 binary32 or binary64 representation");

    using ValueT = T;
    using Bits = std::conditional_t<std::is_same_v<T, float>, std::uint32_t, std::uint64_t>;

    static constexpr bool accepts_size(std::size_t size) noexcept
    {
      return size == sizeof(T);
    }

    constexpr std::expected<T, err::ID> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      if (!accepts_size(bytes.size()))
        return std::unexpected(err::ID::CodecInvalidSize);

      Bits bits{};
      for (std::size_t i = 0; i < bytes.size(); ++i)
        bits |= static_cast<Bits>(bytes[i]) << (i * 8);

      return std::bit_cast<T>(bits);
    }

    constexpr std::optional<err::ID> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      if (!accepts_size(bytes.size()))
        return err::ID::CodecInvalidSize;

      const auto bits = std::bit_cast<Bits>(value);
      for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = static_cast<std::uint8_t>(bits >> (i * 8));

      return std::nullopt;
    }
  };
}
