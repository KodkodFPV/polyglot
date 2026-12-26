# value-codecs Specification

## Purpose

Defines the contract between value bytes and decoded values, and the behavior of the binary and ASCII codecs that the library provides.

## Requirements

### Requirement: Codec contract
A codec SHALL provide `value_type`, `accepts_size(size)`, `decode(bytes)` returning `std::expected<T, err::id>`, and `encode(value, bytes)` returning `std::expected<std::size_t, err::id>`. `encode` writes the value at the start of `bytes`, returns how many bytes it wrote, and MUST NOT change the bytes after them. The type of a `value` or `checksum` MUST equal `value_type`.

#### Scenario: [compile-check] Provided codecs
- **WHEN** a library codec is used through the contract
- **THEN** `decode` and `encode` have the stated result types

#### Scenario: [compile-check] Type mismatch
- **WHEN** a `value<int, ...>` uses a codec whose `value_type` is `std::uint8_t`
- **THEN** the declaration is rejected

#### Scenario: Spare output bytes
- **WHEN** any ASCII codec encodes a value into an output that is two bytes longer than the text
- **THEN** it returns the size of the text, and the last two bytes are unchanged

### Requirement: Codec without state
A codec MUST be default constructible and MUST NOT have state: whatever it can be set to is a part of its type. This applies to the codecs of a `value`, a `length`, a `checksum`, and a size prefix.

#### Scenario: [compile-check] Codec with state
- **GIVEN** a codec with a data member that holds an offset
- **WHEN** a `value`, a `length`, a `checksum`, or a size prefix uses it
- **THEN** the declaration is rejected

#### Scenario: Setting in the type
- **GIVEN** a one-byte codec that adds the offset in its template parameter, and a frame that holds a value with the offset 10 and a message with a list of values with the offset 20
- **WHEN** the value byte is `01` and the list is `01 02`
- **THEN** the value is 11, and the list holds 21 and 22

### Requirement: Value bytes only
The framing layer SHALL pass a codec only the value bytes, without prefixes, terminators, or enclosure markers. It MUST NOT reorder bytes.

#### Scenario: Prefixed and terminated values
- **GIVEN** a one-byte codec behind a one-byte prefix and another before a comma terminator
- **WHEN** the parser receives `01 20 30 2C`
- **THEN** the values are 0x20 and 0x30

### Requirement: Accepted widths
Widths known from the schema SHALL be checked at compile time through `accepts_size`. Other widths MUST be checked by the codec while parsing. An ASCII number codec MUST NOT accept a width smaller than its `Width`, or than its prefix and one digit.

#### Scenario: [compile-check] Known width
- **WHEN** a `float` value with a binary codec has the size `fixed<3>`
- **THEN** the declaration is rejected

#### Scenario: [compile-check] Field narrower than the number
- **WHEN** a value with `decimal<std::uint16_t, 5>`, or with a prefixed `hexadecimal`, has the size `fixed<2>`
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

#### Scenario: ASCII binary digits
- **WHEN** `max_value` is requested for six bytes of a prefixed `ascii::binary` integer
- **THEN** it is 15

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
`codec::ascii::text` SHALL expose a view into the input. It accepts 7-bit characters followed by optional `0x00` padding. The text MAY be empty, with or without padding. Encoding writes only the characters. The codec neither adds nor removes the markers and escapes of an enclosure.

#### Scenario: Padded text
- **WHEN** `4F 4B 00 00` is decoded
- **THEN** the value is `OK` and refers to the input bytes

#### Scenario: Empty text
- **WHEN** zero bytes are decoded, and an empty text is encoded into zero bytes
- **THEN** the value is empty, and encoding returns 0

#### Scenario: Enclosed empty text
- **GIVEN** a comma-delimited list of quotable `text`
- **WHEN** the content is `"",a`
- **THEN** the first element is present and empty, and the second is `a`

#### Scenario: Character after padding
- **WHEN** `41 00 42 00` is decoded
- **THEN** decoding returns `codec_invalid_format`

#### Scenario: Character outside ASCII
- **WHEN** a byte above `7F` is decoded or encoded
- **THEN** the codec returns `codec_invalid_character`

#### Scenario: Text longer than the field
- **WHEN** four characters are encoded into three bytes
- **THEN** encoding returns `codec_value_out_of_range`

### Requirement: ASCII decimal integers
`codec::ascii::decimal<T, Width>` SHALL write the digits after an optional minus sign. Decoding accepts `0x00` only after the digits.

#### Scenario: Spare bytes
- **WHEN** -42 is encoded into five bytes, and `2D 34 32 00 00` is decoded
- **THEN** encoding writes `2D 34 32`, returns 3, and leaves the last two bytes unchanged, and the decoded value is -42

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
`codec::ascii::hexadecimal<T, Prefix, LetterCase, Width>` SHALL write the shortest form, with one digit for zero, unless `Width` asks for more bytes.

#### Scenario: Zero padding
- **WHEN** 0x0FFF is encoded as a 16-bit integer with a `Width` of 6 and the lower prefix
- **THEN** the text is `0x0FFF`

#### Scenario: Shortest form
- **WHEN** 0 is encoded with the default `Width`
- **THEN** the text is `0`

#### Scenario: Spare output bytes
- **WHEN** 0x2A is encoded into four bytes with the default `Width`
- **THEN** the first two bytes are `2A`, encoding returns 2, and the last two bytes are unchanged

#### Scenario: Output too short
- **WHEN** the output is one byte shorter than the text
- **THEN** encoding returns `codec_value_out_of_range` and leaves the output unchanged

### Requirement: Hexadecimal input
`hexadecimal` decoding SHALL accept any number of leading zeros, and `0x00` only after the digits. At least one digit is required.

#### Scenario: Longest prefixed input
- **WHEN** `-0x0000000000000001` is decoded as a signed 64-bit integer
- **THEN** the value is -1

#### Scenario: One digit too many
- **WHEN** `0x10000000000000000` is decoded as an unsigned 64-bit integer
- **THEN** decoding returns `codec_value_out_of_range`

#### Scenario: Many leading zeros
- **WHEN** `-0x00000000000000001` is decoded as a signed 64-bit integer
- **THEN** the value is -1

#### Scenario: Zero byte after the digits
- **WHEN** `0x1` followed by `00` is decoded
- **THEN** the value is 1

#### Scenario: Zero byte between digits
- **WHEN** `31 00 32` is decoded
- **THEN** decoding returns `codec_invalid_character`

#### Scenario: Prefix without digits
- **WHEN** `0x` followed by `00` is decoded
- **THEN** decoding returns `codec_invalid_format`

### Requirement: ASCII binary integers
`codec::ascii::binary<T, Prefix, Width>` SHALL write a number as binary digits, and a negative one as every bit of its two's complement. It supports the prefix policies `none`, `lower` (`0b`), and `upper` (`0B`). Decoding accepts one or more digits, whose value MUST fit the bits of `T`, and `0x00` only after them.

#### Scenario: Negative value
- **WHEN** -42 is encoded as a 16-bit integer with the lower prefix
- **THEN** the text is `0b1111111111010110`, and it decodes to -42

#### Scenario: Different width
- **WHEN** the output is one byte shorter or longer than the text
- **THEN** encoding returns `codec_value_out_of_range` for the shorter one and leaves it unchanged, and returns the size of the text for the longer one

#### Scenario: Every bit by default
- **WHEN** 5 is encoded as an unsigned 8-bit integer without a prefix
- **THEN** the text is `00000101`

#### Scenario: Narrower number
- **GIVEN** `binary<std::uint8_t, bin::prefix::none, 4>`
- **WHEN** 5 and 200 are encoded
- **THEN** the texts are `0101` and `11001000`

#### Scenario: Fewer digits than bits
- **WHEN** `101` followed by `00` is decoded as an unsigned 8-bit integer
- **THEN** the value is 5

#### Scenario: More bits than the type
- **WHEN** `100000000` is decoded as an unsigned 8-bit integer
- **THEN** decoding returns `codec_value_out_of_range`

#### Scenario: Different prefix
- **GIVEN** a codec with the lower prefix
- **WHEN** a text with `0B` is decoded
- **THEN** decoding returns `codec_invalid_format`

### Requirement: ASCII floating-point output
`codec::ascii::floating_point<T, Format, Precision, Width>` SHALL write `float` and `double` as `std::to_chars` does. `Format` is `general` (the default), `fixed`, or `scientific`. `Precision` defaults to 6, MUST be nonnegative, and may round.

#### Scenario: Rounded output with padding
- **GIVEN** the `fixed` format with a precision of 2 and a `Width` of 8
- **WHEN** 12.3456 is encoded
- **THEN** the text is `00012.35`

#### Scenario: Rounded output
- **GIVEN** the `fixed` format with a precision of 2 and the default `Width`
- **WHEN** 12.3456 is encoded into eight bytes
- **THEN** the text is `12.35`, encoding returns 5, and the last three bytes are unchanged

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

### Requirement: Encoded size
A codec whose values take the same number of bytes wherever the schema leaves the width open SHALL declare that number as `encoded_size`. The binary integer and floating-point codecs declare `sizeof(T)`. The ASCII codecs MUST NOT declare it, because their size depends on the value.

#### Scenario: Binary codecs
- **WHEN** `encoded_size` is read from a 32-bit integer codec and from a `double` codec
- **THEN** it is 4 and 8

#### Scenario: [compile-check] ASCII codecs
- **WHEN** the ASCII codecs are examined
- **THEN** none of them declares `encoded_size`

### Requirement: Output that is too short
An ASCII codec SHALL return `codec_value_out_of_range` whenever its output cannot hold the representation, also when the output is empty. The output is then unspecified, unless the codec promises to leave it unchanged.

#### Scenario: Empty output
- **WHEN** a number, or a text of one character, is encoded into zero bytes with any ASCII codec
- **THEN** encoding returns `codec_value_out_of_range`

#### Scenario: One byte missing
- **WHEN** `-42` is encoded into two bytes with `decimal`
- **THEN** encoding returns `codec_value_out_of_range`

### Requirement: Minimum width
`Width`, the last parameter of every ASCII number codec, SHALL be the smallest number of bytes that `encode` writes. A shorter number gets `0` characters after its sign and prefix, and a longer one is written in full. `Width` MUST be positive. It defaults to 1, and in `binary` to the prefix and every bit of `T`. Decoding does not depend on it.

#### Scenario: Leading zeros
- **GIVEN** `decimal<std::int16_t, 5>`
- **WHEN** 5 and -5 are encoded
- **THEN** the texts are `00005` and `-0005`

#### Scenario: Zeros after a prefix
- **GIVEN** an 8-bit `hexadecimal` with the lower prefix, uppercase letters, and a `Width` of 6
- **WHEN** 0x2A is encoded
- **THEN** the text is `0x002A`

#### Scenario: Zeros before a fraction
- **GIVEN** a `floating_point<double>` with the `fixed` format, a precision of 3, and a `Width` of 9
- **WHEN** 807.038 is encoded
- **THEN** the text is `00807.038`

#### Scenario: Number longer than the width
- **GIVEN** `decimal<std::uint16_t, 2>`
- **WHEN** 12345 is encoded
- **THEN** the text is `12345`

#### Scenario: Special floating-point values
- **GIVEN** a `floating_point` codec with a `Width` of 6
- **WHEN** infinity or NaN is encoded
- **THEN** the text is `inf` or `nan`, because zeros before it could not be decoded

#### Scenario: Shorter input
- **GIVEN** `decimal<std::uint16_t, 5>`
- **WHEN** `42` is decoded
- **THEN** the value is 42
