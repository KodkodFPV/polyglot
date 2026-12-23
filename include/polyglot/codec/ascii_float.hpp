#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <algorithm>
#include <charconv>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::codec::ascii
{
  template<typename T, std::chars_format Format = std::chars_format::general, int Precision = 6>
  struct Float
  {
    static_assert(std::is_same_v<T, float> || std::is_same_v<T, double>, "Codec ascii::Float: type must be float or double");
    static_assert(Format == std::chars_format::general || Format == std::chars_format::fixed || Format == std::chars_format::scientific, "Codec ascii::Float: format must be general, fixed, or scientific");
    static_assert(Precision >= 0, "Codec ascii::Float: precision must be nonnegative");

    using ValueT = T;

    static constexpr bool accepts_size(std::size_t) noexcept { return true; }

    std::expected<T, err::ID> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      const auto zero = std::find(bytes.begin(), bytes.end(), std::uint8_t{0});
      const std::size_t text_size = static_cast<std::size_t>(zero - bytes.begin());
      if (text_size == 0)
        return std::unexpected(err::ID::CodecInvalidFormat);
      if (std::find_if(zero, bytes.end(), [](std::uint8_t byte) { return byte != 0; }) != bytes.end())
        return std::unexpected(err::ID::CodecInvalidCharacter);

      const char* first = reinterpret_cast<const char*>(bytes.data());
      const char* last = first + text_size;
      if (text_size == 1 && *first == '-')
        return std::unexpected(err::ID::CodecInvalidFormat);

      T value{};
      const auto result = std::from_chars(first, last, value, Format);
      if (result.ec == std::errc::result_out_of_range)
        return std::unexpected(err::ID::CodecValueOutOfRange);
      if (result.ec != std::errc{} || result.ptr != last)
        return std::unexpected(err::ID::CodecInvalidCharacter);
      return value;
    }

    std::optional<err::ID> encode(T value, std::span<std::uint8_t> bytes) const noexcept
    {
      if (bytes.empty())
        return err::ID::CodecInvalidSize;

      char* first = reinterpret_cast<char*>(bytes.data());
      char* last = reinterpret_cast<char*>(first + bytes.size());
      const auto result = std::to_chars(first, last, value, Format, Precision);
      if (result.ec != std::errc{})
        return err::ID::CodecValueOutOfRange;

      std::fill(result.ptr, first + bytes.size(), '\0');

      return std::nullopt;
    }
  };
}
