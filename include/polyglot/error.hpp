#pragma once

#include <cstdint>


namespace polyglot::err
{
  enum class id : std::uint8_t
  {
    field_invalid_start,
    field_invalid_stop,
    field_invalid_delimiter,
    field_invalid_length,
    field_invalid_size,
    field_invalid_terminator,
    field_invalid_separator,
    field_invalid_quote,
    field_invalid_enum,
    field_omitted,
    container_invalid_count,
    codec_invalid_size,
    codec_invalid_character,
    codec_invalid_format,
    codec_value_out_of_range,
    checksum_invalid,
    frame_not_ready,
    content_unknown,
  };
};
