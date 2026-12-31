#pragma once

#include <cstdint>
#include <string_view>

#include <elib/error.h>


//! The errors of all calls.
namespace polyglot::err
{
  //! @addtogroup calls
  //! @{

  //! Marks an error of polyglot in an elib::error_code: "PLGT".
  inline constexpr std::uint32_t context = 0x504C4754;

  //! Why a call gave no result. The calls return it as a polyglot::error. No ID is 0, because elib reads 0 as success.
  enum class id : std::uint8_t
  {
    field_invalid_start = 1,  //!< Other bytes stand in place of the start marker.
    field_invalid_stop,       //!< Other bytes stand in place of the stop marker.
    field_invalid_delimiter,  //!< Other bytes stand in place of the delimiter.
    field_invalid_length,     //!< A length or a size prefix cannot be read or written, or a field contradicts the end of the frame.
    field_invalid_size,       //!< A field does not fit its known size, or does not use all of it.
    field_invalid_terminator, //!< Other bytes, or none, stand in place of a terminator.
    field_invalid_separator,  //!< Other bytes stand in place of a separator.
    field_invalid_quote,      //!< An opening or closing marker is missing.
    field_invalid_enum,       //!< An enumeration has no case for the bytes or the value.
    field_omitted,            //!< The text stands at an omitted position, or its optional field is absent.
    container_invalid_count,  //!< A container has too few or too many positions.
    codec_invalid_size,       //!< The codec does not accept this number of bytes.
    codec_invalid_character,  //!< The codec does not accept one of the bytes.
    codec_invalid_format,     //!< The bytes are allowed, but form no value.
    codec_value_out_of_range, //!< A value does not fit its type or its field, or the output is too small.
    checksum_invalid,         //!< The checksum is wrong, or cannot be read or written.
    frame_not_ready,          //!< The frame is incomplete. More bytes may complete it.
    content_unknown,          //!< The header selects none of the messages that the frame lists.
  };

  //! @}
}

namespace polyglot
{
  //! @addtogroup calls
  //! @{

  //! The error type of all calls and codecs: an ID with its text and context.
  using error = elib::error<err::id>;

  //! @}
}

namespace elib
{
  //! Gives elib the text and the context of an error.
  template<>
  struct error_traits<polyglot::err::id>
  {
    static constexpr std::uint32_t context = polyglot::err::context;

    //! Returns a constant text. It is empty only for a number that is no ID.
    [[nodiscard]] static constexpr std::string_view message(polyglot::err::id value) noexcept
    {
      using enum polyglot::err::id;

      // Without a default, the compiler can report a missing ID.
      switch (value)
      {
        case field_invalid_start:      return "invalid start marker";
        case field_invalid_stop:       return "invalid stop marker";
        case field_invalid_delimiter:  return "invalid delimiter";
        case field_invalid_length:     return "invalid length";
        case field_invalid_size:       return "invalid field size";
        case field_invalid_terminator: return "invalid terminator";
        case field_invalid_separator:  return "invalid separator";
        case field_invalid_quote:      return "missing opening or closing marker";
        case field_invalid_enum:       return "unknown enumeration case";
        case field_omitted:            return "omitted field";
        case container_invalid_count:  return "invalid number of positions";
        case codec_invalid_size:       return "invalid number of bytes for the codec";
        case codec_invalid_character:  return "invalid character";
        case codec_invalid_format:     return "invalid value format";
        case codec_value_out_of_range: return "value out of range";
        case checksum_invalid:         return "invalid checksum";
        case frame_not_ready:          return "incomplete frame";
        case content_unknown:          return "unknown message";
      }

      return {};
    }
  };
}
