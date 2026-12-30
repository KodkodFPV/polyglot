#pragma once

#include <cstdint>


//! The errors of all calls.
namespace polyglot::err
{
  //! @addtogroup calls
  //! @{

  //! Why a call gave no result.
  enum class id : std::uint8_t
  {
    field_invalid_start,      //!< Other bytes stand in place of the start marker.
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
};
