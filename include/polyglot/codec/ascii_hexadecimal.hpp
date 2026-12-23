#pragma once

#include <cstdint>
#include <cstddef>
#include <bit>
#include <limits>
#include <type_traits>
#include <algorithm>
#include <charconv>
#include <array>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::codec::ascii
{
  namespace hex
  {
    enum class Prefix : std::uint8_t
    {
      None,
      Lower,
      Upper,
    };

    enum class LetterCase : std::uint8_t
    {
      Lower,
      Upper,
      Mixed,
    };
  }

  template<typename T, hex::Prefix Prefix = hex::Prefix::None, hex::LetterCase LetterCase = hex::LetterCase::Upper, bool ZeroPadding = false>
  struct Hexadecimal
  {
    static_assert(std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= 8, "Codec ascii::Hexadecimal: type must be a non-bool integer of at most 64 bits");

    using ValueT = T;

    static constexpr bool accepts_size(std::size_t) noexcept { return true; }

    static constexpr T max_value(std::size_t size) noexcept
    {
      constexpr std::size_t prefix_size = Prefix == hex::Prefix::None ? 0 : 2;
      constexpr std::size_t width = 2 * sizeof(T);

      if (size <= prefix_size)
        return 0;

      const auto digits = size - prefix_size;

      return digits >= width ? std::numeric_limits<T>::max() : static_cast<T>((std::uint64_t{1} << (4 * digits)) - 1);
    }

    static constexpr std::optional<err::ID> is_valid(std::span<const std::uint8_t> bytes) noexcept
    {
      if (bytes.empty())
        return err::ID::CodecInvalidFormat;

      if constexpr (std::is_signed_v<T>)
        if (bytes.front() == '-')
          bytes = bytes.subspan(1);

      if (bytes.empty())
        return err::ID::CodecInvalidFormat;

      if constexpr (Prefix != hex::Prefix::None)
      {
        constexpr auto prefix_letter = Prefix == hex::Prefix::Lower ? 'x' : 'X';
        if (bytes.size() < 3 || bytes[0] != '0' || bytes[1] != prefix_letter)
          return err::ID::CodecInvalidFormat;
        bytes = bytes.subspan(2);
      }

      for (auto byte : bytes)
      {
        bool valid = byte >= '0' && byte <= '9';
        if constexpr (LetterCase != hex::LetterCase::Upper)
          valid = valid || (byte >= 'a' && byte <= 'f');
        if constexpr (LetterCase != hex::LetterCase::Lower)
          valid = valid || (byte >= 'A' && byte <= 'F');
        if (!valid)
          return err::ID::CodecInvalidCharacter;
      }

      return std::nullopt;
    }

    constexpr std::expected<T, err::ID> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      auto invalid = is_valid(bytes);
      if (invalid)
        return std::unexpected(*invalid);

      auto convert = [](std::span<const std::uint8_t> bytes) -> std::expected<T, err::ID>
      {
        const char* first = reinterpret_cast<const char*>(bytes.data());
        const char* last = reinterpret_cast<const char*>(bytes.data() + bytes.size());
        T value{};

        const auto result = std::from_chars(first, last, value, 16);
        if (result.ec == std::errc::result_out_of_range)
          return std::unexpected(err::ID::CodecValueOutOfRange);
        if (result.ec != std::errc{} || result.ptr != last)
          return std::unexpected(err::ID::CodecInvalidFormat);

        return value;
      };

      if constexpr (Prefix == hex::Prefix::None)
      {
        return convert(bytes);
      }
      else
      {
        if (bytes.size() > 19)
          return std::unexpected(err::ID::CodecInvalidFormat);

        const bool negative = std::is_signed_v<T> && bytes.front() == '-';
        bytes = bytes.subspan(negative ? 3 : 2);

        if (!negative)
          return convert(bytes);

        std::array<std::uint8_t, 19> buffer{};
        buffer[0] = '-';
        std::copy(bytes.begin(), bytes.end(), buffer.begin() + 1);

        return convert({buffer.data(), bytes.size() + 1});
      }
    }

    constexpr std::optional<err::ID> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      constexpr std::size_t prefix_size = Prefix == hex::Prefix::None ? 0 : 2;
      constexpr std::size_t width = 2 * sizeof(T);

      auto hex_digits = [](auto number) -> std::size_t
      {
        return std::max<std::size_t>(1, (std::bit_width(number) + 3) / 4);
      };

      auto convert = [&]<typename V>(V number) -> std::optional<err::ID>
      {
        char* first = reinterpret_cast<char*>(bytes.data());
        char* last = reinterpret_cast<char*>(first + bytes.size());
        const auto result = std::to_chars(first, last, number, 16);
        if (result.ec != std::errc{})
          return err::ID::CodecValueOutOfRange;

        char* end = result.ptr;
        if constexpr (ZeroPadding)
        {
          const auto padding = width - static_cast<std::size_t>(end - first);
          if (padding != 0)
            std::copy_backward(first, end, first + width);
          std::fill_n(first, padding, '0');
          end = first + width;
        }

        if constexpr (LetterCase == hex::LetterCase::Upper)
        {
          for (char* p = first; p != end; ++p)
            if (*p >= 'a' && *p <= 'f')
              *p = static_cast<char>(*p - 'a' + 'A');
        }

        return std::nullopt;
      };

      auto add_prefix = [&]()
      {
        if constexpr (Prefix != hex::Prefix::None)
        {
          bytes[0] = '0';
          bytes[1] = Prefix == hex::Prefix::Lower ? 'x' : 'X';
          bytes = bytes.subspan(2);
        }
      };

      if constexpr (std::is_signed_v<T>)
      {
        using U = std::make_unsigned_t<T>;
        U absolute = static_cast<U>(value);
        const bool negative = value < 0;
        if (negative)
          absolute = static_cast<U>(U{} - absolute);

        std::size_t required = prefix_size + (ZeroPadding ? width : hex_digits(absolute));
        if (negative)
          ++required;
        if (bytes.size() < required)
          return err::ID::CodecValueOutOfRange;

        if (negative)
        {
          bytes.front() = '-';
          bytes = bytes.subspan(1);
        }
        add_prefix();
        return convert(absolute);
      }
      else
      {
        const std::size_t required = prefix_size + (ZeroPadding ? width : hex_digits(value));
        if (bytes.size() < required)
          return err::ID::CodecValueOutOfRange;

        add_prefix();
        return convert(value);
      }
    }
  };
}
