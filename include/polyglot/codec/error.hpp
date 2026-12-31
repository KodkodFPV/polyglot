#pragma once

#include <cstdint>
#include <string_view>

#include <elib/error.h>


namespace polyglot::err
{
  //! @addtogroup codecs
  //! @{

  //! Why a codec gave no value or no bytes.
  enum class codec : std::uint8_t
  {
    invalid_size = 1,        //!< The codec does not accept this number of bytes.
    invalid_character,       //!< The codec does not accept one of the bytes.
    invalid_format,          //!< The bytes are allowed, but form no value.
    value_out_of_range,      //!< A value does not fit its type or its field.
    output_buffer_too_small, //!< The output has no room for the value. In a field of a fixed size, this output is the field.
  };

  //! @}
}

namespace elib
{
  //! Gives elib the texts and the context of the errors in polyglot::err::codec.
  template<>
  struct error_traits<polyglot::err::codec>
  {
    static constexpr std::uint32_t context = 0x504C4743; // "PLGC"

    //! Returns a constant text. It is empty only for a number that is no ID.
    [[nodiscard]] static constexpr std::string_view message(polyglot::err::codec value) noexcept
    {
      using enum polyglot::err::codec;

      // Without a default, the compiler can report a missing ID.
      switch (value)
      {
        case invalid_size:            return "invalid number of bytes for the codec";
        case invalid_character:       return "invalid character";
        case invalid_format:          return "invalid value format";
        case value_out_of_range:      return "value out of range";
        case output_buffer_too_small: return "output buffer of the codec too small";
      }

      return {};
    }
  };
}

namespace polyglot
{
  //! @addtogroup codecs
  //! @{

  //! The error type of every codec in polyglot::codec.
  using codec_error = elib::error<err::codec>;

  //! @}
}
