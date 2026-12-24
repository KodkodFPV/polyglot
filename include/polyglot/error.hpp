#pragma once

#include <cstdint>


namespace polyglot::err
{
  enum class ID : std::uint8_t
  {
    FieldInvalidStart,
    FieldInvalidStop,
    FieldInvalidDelimiter,
    FieldInvalidLength,
    FieldInvalidSize,
    FieldInvalidTerminator,
    FieldInvalidSeparator,
    FieldInvalidQuote,
    FieldInvalidEnum,
    ContainerInvalidCount,
    CodecInvalidSize,
    CodecInvalidCharacter,
    CodecInvalidFormat,
    CodecValueOutOfRange,
    ChecksumInvalid,
    FrameNotReady,
    ContentUnknown,
  };
};
