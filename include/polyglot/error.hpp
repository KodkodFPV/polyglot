#pragma once

#include <cstdint>


namespace polyglot::err
{
  enum class ID : std::uint8_t
  {
    FieldNotReady,
    FieldInvalidStart,
    FieldInvalidStop,
    FieldInvalidDelimetr,
    FieldInvalidLength,
    FieldInvalidEnum,
    FieldInvalidIndex,
    CodecInvalidSize,
    CodecInvalidCharacter,
    CodecInvalidFormat,
    CodecValueOutOfRange,
    ChecksumNotRead,
    ChecksumInvalid,
    FrameNotReady,
    FrameLengthNotRead,
    FrameInvalidSize,
  };
};
