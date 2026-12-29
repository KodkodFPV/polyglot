#pragma once

#include <cstdint>
#include <cstddef>
#include <string_view>
#include <span>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::codec::ascii
{
  //! @addtogroup codecs
  //! @{

  /**
   * Checks a text of 7-bit characters. It does not know quotes and escapes.
   *
   * `value<std::string_view, size::terminated<'\n'>, ascii::text>`
   */
  struct text
  {
    using value_type = std::string_view;

    //! Accepts every number of bytes.
    static constexpr bool accepts_size(std::size_t) noexcept { return true; }

    //! Returns a view of the bytes without the zeros behind the text.
    constexpr std::expected<std::string_view, err::id> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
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

    //! Copies the text to the start of the output, and returns its size.
    constexpr std::expected<std::size_t, err::id> encode(std::string_view value, std::span<std::uint8_t> bytes) const noexcept
    {
      if (value.size() > bytes.size())
        return std::unexpected(err::id::codec_value_out_of_range);

      for (char character : value)
        if (character == 0 || static_cast<unsigned char>(character) > 0x7F)
          return std::unexpected(err::id::codec_invalid_character);

      for (std::size_t i = 0; i < value.size(); ++i)
        bytes[i] = static_cast<std::uint8_t>(value[i]);

      return value.size();
    }
  };

  //! @}
}
