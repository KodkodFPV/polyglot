# value-codecs Specification

## Purpose

Defines the contract between value bytes and decoded values, and the behavior of the binary and ASCII codecs that the library provides.

## Requirements

### Requirement: Codec contract
A codec SHALL provide `value_type`, `accepts_size(size)`, `decode(bytes)` returning `std::expected<T, err::id>`, and `encode(value, bytes)` returning `std::optional<err::id>`, where an empty optional means success. The type of a `value` or `checksum` MUST equal `value_type`.

#### Scenario: [compile-check] Provided codecs
- **WHEN** a library codec is used through the contract
- **THEN** `decode` and `encode` have the stated result types

#### Scenario: [compile-check] Type mismatch
- **WHEN** a `value<int, ...>` uses a codec whose `value_type` is `std::uint8_t`
- **THEN** the declaration is rejected

### Requirement: Value bytes only
The framing layer SHALL pass a codec only the value bytes, without prefixes, terminators, or enclosure markers. It MUST NOT reorder bytes.

#### Scenario: Prefixed and terminated values
- **GIVEN** a one-byte codec behind a one-byte prefix and another before a comma terminator
- **WHEN** the parser receives `01 20 30 2C`
- **THEN** the values are 0x20 and 0x30

### Requirement: Accepted widths
Widths known from the schema SHALL be checked at compile time through `accepts_size`. Other widths MUST be checked by the codec while parsing.

#### Scenario: [compile-check] Known width
- **WHEN** a `float` value with a binary codec has the size `fixed<3>`
- **THEN** the declaration is rejected

#### Scenario: Width from the wire
- **GIVEN** a terminated value with a one-byte integer codec
- **WHEN** two value bytes arrive
- **THEN** parsing returns `codec_invalid_size`

### Requirement: Largest stated size
A codec for sizes SHALL be allowed to declare `max_value(size)`, the largest value that an accepted width can represent. The integer codecs declare it. Without it, only the range of `T` limits a size.

#### Scenario: Binary widths
- **WHEN** `max_value` is requested for seven bytes of an unsigned 64-bit binary integer
- **THEN** it is `0xFFFFFFFFFFFFFF`

#### Scenario: Decimal digits
- **WHEN** `max_value` is requested for two digits of a decimal integer
- **THEN** it is 99

#### Scenario: Hexadecimal prefix
- **WHEN** `max_value` is requested for four bytes of a prefixed hexadecimal integer
- **THEN** it is `0xFF`, because the prefix takes two of the bytes

### Requirement: Binary integers
`codec::bin::integer_le<T>` and `integer_be<T>` SHALL convert signed and unsigned 8, 16, 32, and 64-bit integers of one byte through `sizeof(T)` bytes. `LE` is least significant byte first, and `BE` is most significant byte first.

#### Scenario: Big-endian order
- **WHEN** `0x12345678` is encoded into four bytes with `integer_be`
- **THEN** the bytes are `12 34 56 78`

#### Scenario: Little-endian order
- **WHEN** `01 02` is decoded with a 16-bit `integer_le`
- **THEN** the value is 513

#### Scenario: Unsupported width
- **WHEN** a 64-bit codec receives zero or nine bytes
- **THEN** it returns `codec_invalid_size`

### Requirement: Narrow binary integers
Decoding a signed binary integer from fewer bytes than its type SHALL extend its sign. Encoding MUST reject a value that does not fit the output width with `codec_value_out_of_range`.

#### Scenario: Sign extension
- **WHEN** `80 00` is decoded with a 64-bit signed `integer_be`
- **THEN** the value is -32768

#### Scenario: Value that does not fit
- **WHEN** 128 or -129 is encoded into one byte with a signed codec
- **THEN** encoding returns `codec_value_out_of_range` and leaves the output unchanged

### Requirement: Binary floating point
`codec::bin::float_le<T>` and `float_be<T>` SHALL convert IEEE 754 `float` and `double` in exactly 4 or 8 bytes and keep NaN payloads.

#### Scenario: Big-endian float
- **WHEN** `1.0f` is encoded with `float_be`
- **THEN** the bytes are `3F 80 00 00`

#### Scenario: NaN payload
- **WHEN** a NaN with a payload is encoded and decoded
- **THEN** its bits are unchanged

#### Scenario: Wrong width
- **WHEN** a `float` codec receives three or five bytes
- **THEN** it returns `codec_invalid_size`

### Requirement: ASCII text
`codec::ascii::text` SHALL expose a `std::string_view` into the input. It accepts 7-bit characters followed by optional `0x00` padding and requires a nonempty field. Encoding MUST fill unused bytes with `0x00`.

#### Scenario: Padded text
- **WHEN** `4F 4B 00 00` is decoded
- **THEN** the value is `OK` and refers to the input bytes

#### Scenario: Character after padding
- **WHEN** `41 00 42 00` is decoded
- **THEN** decoding returns `codec_invalid_format`

#### Scenario: Character outside ASCII
- **WHEN** a byte above `7F` is decoded or encoded
- **THEN** the codec returns `codec_invalid_character`

#### Scenario: Text longer than the field
- **WHEN** four characters are encoded into three bytes
- **THEN** encoding returns `codec_value_out_of_range` and leaves the output unchanged

### Requirement: ASCII decimal integers
`codec::ascii::decimal<T>` SHALL write digits at the start of the field and fill unused bytes with `0x00`. Decoding accepts `0x00` only after the digits.

#### Scenario: Spare bytes
- **WHEN** -42 is encoded into five bytes
- **THEN** the bytes are `2D 34 32 00 00`, and they decode to -42

#### Scenario: Zero byte between digits
- **WHEN** `34 00 32 00` is decoded
- **THEN** decoding returns `codec_invalid_character`

#### Scenario: Explicit plus sign
- **WHEN** `+42` is decoded
- **THEN** decoding returns `codec_invalid_character`

#### Scenario: Value outside the type
- **WHEN** `18446744073709551616` is decoded as an unsigned 64-bit integer
- **THEN** decoding returns `codec_value_out_of_range`

### Requirement: Hexadecimal prefix
`codec::ascii::hexadecimal` SHALL use the prefix policy `none`, `lower` (`0x`), or `upper` (`0X`). A configured prefix is both written and required, and a sign precedes it.

#### Scenario: Signed value with a prefix
- **WHEN** -42 is encoded with the lower prefix
- **THEN** the text is `-0x2A`

#### Scenario: Missing or different prefix
- **GIVEN** a codec with the lower prefix
- **WHEN** `-002A` or `-0X2A` is decoded
- **THEN** decoding returns `codec_invalid_format`

### Requirement: Hexadecimal letter case
The letter case SHALL be `lower`, `upper`, or `mixed`. `mixed` accepts both cases and writes lowercase; the others accept only their own case. The prefix and the letter case are independent.

#### Scenario: Mixed case
- **GIVEN** a codec with `mixed` letters
- **WHEN** `aB` is decoded and 0xAB is encoded
- **THEN** the value is 0xAB, and the text is `ab`

#### Scenario: Wrong case
- **GIVEN** a codec with `lower` letters and the lower prefix
- **WHEN** `0xAABBCCDD` is decoded
- **THEN** decoding returns `codec_invalid_character`

### Requirement: Hexadecimal width
With `ZeroPadding = true`, `hexadecimal` SHALL write exactly `2 * sizeof(T)` digits. With `false` it writes the shortest form, with one digit for zero. Encoding MUST leave extra output bytes untouched and reject an output that is too short.

#### Scenario: Zero padding
- **WHEN** 0x0FFF is encoded as a 16-bit integer with zero padding and the lower prefix
- **THEN** the text is `0x0FFF`

#### Scenario: Shortest form
- **WHEN** 0 is encoded without zero padding
- **THEN** the text is `0`

#### Scenario: Spare output bytes
- **WHEN** 0x2A is encoded into four bytes without zero padding
- **THEN** the first two bytes are `2A`, and the last two are unchanged

#### Scenario: Output too short
- **WHEN** the output is one byte shorter than the text
- **THEN** encoding returns `codec_value_out_of_range` and leaves the output unchanged

### Requirement: Hexadecimal input
`hexadecimal` decoding SHALL receive only the representation itself, without padding. Prefixed input longer than 19 bytes (`-0x` and 16 digits) MUST return `codec_invalid_format`, even when leading zeros make the value fit.

#### Scenario: Longest prefixed input
- **WHEN** `-0x0000000000000001` is decoded as a signed 64-bit integer
- **THEN** the value is -1

#### Scenario: One digit too many
- **WHEN** `-0x00000000000000001` is decoded as a signed 64-bit integer
- **THEN** decoding returns `codec_invalid_format`

#### Scenario: Zero byte after the digits
- **WHEN** `0x1` followed by `00` is decoded
- **THEN** decoding returns `codec_invalid_character`

### Requirement: ASCII binary integers
`codec::ascii::binary<T, Prefix>` SHALL write one character per bit of `T`. It supports the prefix policies `none`, `lower` (`0b`), and `upper` (`0B`), and accepts only its exact width, including the prefix.

#### Scenario: Negative value
- **WHEN** -42 is encoded as a 16-bit integer with the lower prefix
- **THEN** the text is `0b1111111111010110`

#### Scenario: Different width
- **WHEN** the output is one byte shorter or longer than the exact width
- **THEN** encoding returns `codec_invalid_size` and leaves the output unchanged

#### Scenario: Different prefix
- **GIVEN** a codec with the lower prefix
- **WHEN** a text with `0B` is decoded
- **THEN** decoding returns `codec_invalid_format`

### Requirement: ASCII floating-point output
`codec::ascii::floating_point<T, Format, Precision>` SHALL write `float` and `double` as `std::to_chars` does. `Format` is `general` (the default), `fixed`, or `scientific`. `Precision` defaults to 6, MUST be nonnegative, and may round. Spare bytes are filled with `0x00`, and a value that does not fit is rejected.

#### Scenario: Rounded output with padding
- **GIVEN** the `fixed` format with a precision of 2
- **WHEN** 12.3456 is encoded into eight bytes
- **THEN** the text is `12.35`, followed by three zero bytes

#### Scenario: Output too short
- **WHEN** `-12.5` is encoded into four bytes
- **THEN** encoding returns `codec_value_out_of_range`

#### Scenario: Unsupported parameters
- **WHEN** the format is `hex` or the precision is negative
- **THEN** the declaration is rejected at compile time

### Requirement: ASCII floating-point input
`floating_point` decoding SHALL follow `std::from_chars` in the selected format and accept infinity and NaN. It accepts `0x00` only after the text and MUST reject values outside the range of `T`. NaN payload bits are not preserved.

#### Scenario: Format is enforced
- **GIVEN** the `fixed` format
- **WHEN** `1e3` is decoded
- **THEN** decoding returns `codec_invalid_character`

#### Scenario: Special values
- **WHEN** `inf`, `-INFINITY`, or `nan` is decoded
- **THEN** the value is infinity, negative infinity, or NaN

#### Scenario: Value outside the type
- **WHEN** `1e1000` is decoded
- **THEN** decoding returns `codec_value_out_of_range`

#### Scenario: Zero byte inside the text
- **WHEN** `31 00 32 00` is decoded
- **THEN** decoding returns `codec_invalid_character`
