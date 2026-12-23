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

#include <polyglot/error.hpp>


namespace polyglot::codec::ascii
{
  template<typename T>
  struct Decimal
  {
    static_assert(std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= 8, "Codec ascii::Decimal: type must be a non-bool integer of at most 64 bits");

    using ValueT = T;

    static constexpr bool accepts_size(std::size_t) noexcept { return true; }

    static constexpr T max_value(std::size_t size) noexcept
    {
      constexpr T limit = std::numeric_limits<T>::max();
      T value{};

      for (std::size_t digit = 0; digit < size && value != limit; ++digit)
        value = value > (limit - 9) / 10 ? limit : static_cast<T>(value * 10 + 9);

      return value;
    }

    static constexpr std::optional<err::ID> is_valid(std::span<const std::uint8_t> bytes)
    {
      if (bytes.empty())
        return err::ID::CodecInvalidFormat;

      if constexpr (std::is_signed_v<T>)
      {
        if (bytes.front() == '-')
          bytes = bytes.subspan(1);

        if (bytes.empty() || bytes.front() == 0x00)
          return err::ID::CodecInvalidFormat;
      }

      bool has_digit = false;
      bool padding = false;

      for (std::uint8_t byte : bytes)
      {
        if (byte == 0x00)
          padding = true;
        else if (padding || byte < '0' || byte > '9')
          return err::ID::CodecInvalidCharacter;
        else
          has_digit = true;
      }

      if (has_digit)
        return std::nullopt;

      return err::ID::CodecInvalidFormat;
    }

    constexpr std::expected<T, err::ID> decode(std::span<const std::uint8_t> bytes) const noexcept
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
        return std::unexpected(err::ID::CodecInvalidFormat);
      if (result.ec == std::errc::result_out_of_range)
        return std::unexpected(err::ID::CodecValueOutOfRange);

      return value;
    }

    constexpr std::optional<err::ID> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      if (bytes.empty())
        return err::ID::CodecInvalidFormat;

      char* first = reinterpret_cast<char*>(bytes.data());
      char* last = reinterpret_cast<char*>(first + bytes.size());
      const auto result = std::to_chars(first, last, value, 10);
      if (result.ec == std::errc::value_too_large)
        return err::ID::CodecValueOutOfRange;

      const std::size_t written = static_cast<std::size_t>(result.ptr - first);
      for (std::size_t i = written; i < bytes.size(); ++i)
        bytes[i] = 0;
      return std::nullopt;
    }
  };
}
