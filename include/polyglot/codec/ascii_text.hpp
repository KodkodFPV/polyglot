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
  struct Text
  {
    using ValueT = std::string_view;

    static constexpr bool accepts_size(std::size_t size) noexcept { return size > 0; }

    constexpr std::expected<std::string_view, err::ID> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      if (bytes.empty())
        return std::unexpected(err::ID::CodecInvalidSize);

      std::size_t text_size = bytes.size();
      bool padding = false;

      for (std::size_t i = 0; i < bytes.size(); ++i)
      {
        if (bytes[i] > 0x7F)
          return std::unexpected(err::ID::CodecInvalidCharacter);
        if (bytes[i] == 0)
        {
          if (!padding)
            text_size = i;
          padding = true;
        }
        else if (padding)
          return std::unexpected(err::ID::CodecInvalidFormat);
      }

      return std::string_view{reinterpret_cast<const char*>(bytes.data()), text_size};
    }

    constexpr std::optional<err::ID> encode(std::string_view text, std::span<std::uint8_t> bytes) const noexcept
    {
      if (bytes.empty())
        return err::ID::CodecInvalidSize;
      if (text.size() > bytes.size())
        return err::ID::CodecValueOutOfRange;

      for (char character : text)
        if (character == 0 || static_cast<unsigned char>(character) > 0x7F)
          return err::ID::CodecInvalidCharacter;

      for (std::size_t i = 0; i < text.size(); ++i)
        bytes[i] = static_cast<std::uint8_t>(text[i]);
      for (std::size_t i = text.size(); i < bytes.size(); ++i)
        bytes[i] = 0;

      return std::nullopt;
    }
  };
}
