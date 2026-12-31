#pragma once

#include <cstdint>
#include <string_view>

#include <elib/error.h>


namespace polyglot::err
{
  //! @addtogroup calls
  //! @{

  //! Why a field of the schema does not have the bytes or the value that it requires.
  enum class field : std::uint8_t
  {
    invalid_start = 1,       //!< Other bytes stand in place of the start marker.
    invalid_stop,            //!< Other bytes stand in place of the stop marker.
    invalid_delimiter,       //!< Other bytes stand in place of the delimiter.
    invalid_length,          //!< A size does not fit the number type of its length or prefix, a received one is not possible, or a field contradicts the end of the frame.
    invalid_checksum,        //!< The checksum is wrong.
    invalid_enum,            //!< An enumeration has no case for the bytes or the value.
    invalid_size,            //!< The given bytes do not have the fixed size of their field.
    output_buffer_too_small, //!< The output has no room for a field, or for a part of it that no codec writes.
  };

  //! @}
}

namespace elib
{
  //! Gives elib the texts and the context of the errors in polyglot::err::field.
  template<>
  struct error_traits<polyglot::err::field>
  {
    static constexpr std::uint32_t context = 0x504C4746; // "PLGF"

    //! Returns a constant text. It is empty only for a number that is no ID.
    [[nodiscard]] static constexpr std::string_view message(polyglot::err::field value) noexcept
    {
      using enum polyglot::err::field;

      // Without a default, the compiler can report a missing ID.
      switch (value)
      {
        case invalid_start:           return "invalid start marker";
        case invalid_stop:            return "invalid stop marker";
        case invalid_delimiter:       return "invalid delimiter";
        case invalid_length:          return "invalid length";
        case invalid_checksum:        return "invalid checksum";
        case invalid_enum:            return "unknown enumeration case";
        case invalid_size:            return "invalid field size";
        case output_buffer_too_small: return "output buffer of the field too small";
      }

      return {};
    }
  };
}

namespace polyglot
{
  //! @addtogroup calls
  //! @{

  //! The error type of decode() and encode() of a field without a codec. A codec may have errors of its own.
  using field_error = elib::error<err::field>;

  //! @}
}
