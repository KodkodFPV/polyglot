#pragma once

#include <cstdint>
#include <cstddef>
#include <string_view>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::codec::ascii
{
  struct text
  {
    using value_type = std::string_view;

    static constexpr bool accepts_size(std::size_t size) noexcept { return size > 0; }

    constexpr std::expected<std::string_view, err::id> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      if (bytes.empty())
        return std::unexpected(err::id::codec_invalid_size);

      std::size_t text_size = bytes.size();
      bool padding = false;

      for (std::size_t i = 0; i < bytes.size(); ++i)
      {
        if (bytes[i] > 0x7F)
          return std::unexpected(err::id::codec_invalid_character);
        if (bytes[i] == 0)
        {
          if (!padding)
            text_size = i;
          padding = true;
        }
        else if (padding)
          return std::unexpected(err::id::codec_invalid_format);
      }

      return std::string_view{reinterpret_cast<const char*>(bytes.data()), text_size};
    }

    constexpr std::optional<err::id> encode(std::string_view value, std::span<std::uint8_t> bytes) const noexcept
    {
      if (bytes.empty())
        return err::id::codec_invalid_size;
      if (value.size() > bytes.size())
        return err::id::codec_value_out_of_range;

      for (char character : value)
        if (character == 0 || static_cast<unsigned char>(character) > 0x7F)
          return err::id::codec_invalid_character;

      for (std::size_t i = 0; i < value.size(); ++i)
        bytes[i] = static_cast<std::uint8_t>(value[i]);
      for (std::size_t i = value.size(); i < bytes.size(); ++i)
        bytes[i] = 0;

      return std::nullopt;
    }
  };
}
