# Spec Delta

## MODIFIED Requirements

### Requirement: Codec contract
A codec SHALL provide `value_type`, `accepts_size(size)`, `decode(bytes)` returning a `std::expected` of `T`, and `encode(value, bytes)` returning a `std::expected` of `std::size_t`. `encode` writes the value at the start of `bytes`, returns how many bytes it wrote, and MUST NOT change the bytes after them. The type of a `value` or `checksum` MUST equal `value_type`.

#### Scenario: [compile-check] Provided codecs
- **WHEN** a library codec is used through the contract
- **THEN** `decode` and `encode` have the stated result types

#### Scenario: [compile-check] Type mismatch
- **WHEN** a `value<int, ...>` uses a codec whose `value_type` is `std::uint8_t`
- **THEN** the declaration is rejected

#### Scenario: Spare output bytes
- **WHEN** any ASCII codec encodes a value into an output that is two bytes longer than the text
- **THEN** it returns the size of the text, and the last two bytes are unchanged

#### Scenario: [compile-check] Bare ID as the error type
- **WHEN** a `value`, a `length`, a `checksum`, or a size prefix uses a codec whose `decode` or `encode` returns a `std::expected` with the error type `err::codec`, or with `int`, which does not convert
- **THEN** the declaration is rejected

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
- **THEN** parsing returns `codec::invalid_size`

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
- **THEN** it returns `codec::invalid_size`

### Requirement: Narrow binary integers
Decoding a signed binary integer from fewer bytes than its type SHALL extend its sign. Encoding MUST reject a value that does not fit the output width with `codec::value_out_of_range`.

#### Scenario: Sign extension
- **WHEN** `80 00` is decoded with a 64-bit signed `integer_be`
- **THEN** the value is -32768

#### Scenario: Value that does not fit
- **WHEN** 128 or -129 is encoded into one byte with a signed codec
- **THEN** encoding returns `codec::value_out_of_range` and leaves the output unchanged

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
- **THEN** it returns `codec::invalid_size`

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
- **THEN** decoding returns `codec::invalid_format`

#### Scenario: Character outside ASCII
- **WHEN** a byte above `7F` is decoded or encoded
- **THEN** the codec returns `codec::invalid_character`

#### Scenario: Text longer than the field
- **WHEN** four characters are encoded into three bytes
- **THEN** encoding returns `codec::output_buffer_too_small`

### Requirement: ASCII decimal integers
`codec::ascii::decimal<T, Width>` SHALL write the digits after an optional minus sign. Decoding accepts `0x00` only after the digits.

#### Scenario: Spare bytes
- **WHEN** -42 is encoded into five bytes, and `2D 34 32 00 00` is decoded
- **THEN** encoding writes `2D 34 32`, returns 3, and leaves the last two bytes unchanged, and the decoded value is -42

#### Scenario: Zero byte between digits
- **WHEN** `34 00 32 00` is decoded
- **THEN** decoding returns `codec::invalid_character`

#### Scenario: Explicit plus sign
- **WHEN** `+42` is decoded
- **THEN** decoding returns `codec::invalid_character`

#### Scenario: Value outside the type
- **WHEN** `18446744073709551616` is decoded as an unsigned 64-bit integer
- **THEN** decoding returns `codec::value_out_of_range`

### Requirement: Hexadecimal prefix
`codec::ascii::hexadecimal` SHALL use the prefix policy `none`, `lower` (`0x`), or `upper` (`0X`). A configured prefix is both written and required, and a sign precedes it.

#### Scenario: Signed value with a prefix
- **WHEN** -42 is encoded with the lower prefix
- **THEN** the text is `-0x2A`

#### Scenario: Missing or different prefix
- **GIVEN** a codec with the lower prefix
- **WHEN** `-002A` or `-0X2A` is decoded
- **THEN** decoding returns `codec::invalid_format`

### Requirement: Hexadecimal letter case
The letter case SHALL be `lower`, `upper`, or `mixed`. `mixed` accepts both cases and writes lowercase; the others accept only their own case. The prefix and the letter case are independent.

#### Scenario: Mixed case
- **GIVEN** a codec with `mixed` letters
- **WHEN** `aB` is decoded and 0xAB is encoded
- **THEN** the value is 0xAB, and the text is `ab`

#### Scenario: Wrong case
- **GIVEN** a codec with `lower` letters and the lower prefix
- **WHEN** `0xAABBCCDD` is decoded
- **THEN** decoding returns `codec::invalid_character`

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
- **THEN** encoding returns `codec::output_buffer_too_small` and leaves the output unchanged

### Requirement: Hexadecimal input
`hexadecimal` decoding SHALL accept any number of leading zeros, and `0x00` only after the digits. At least one digit is required.

#### Scenario: Longest prefixed input
- **WHEN** `-0x0000000000000001` is decoded as a signed 64-bit integer
- **THEN** the value is -1

#### Scenario: One digit too many
- **WHEN** `0x10000000000000000` is decoded as an unsigned 64-bit integer
- **THEN** decoding returns `codec::value_out_of_range`

#### Scenario: Many leading zeros
- **WHEN** `-0x00000000000000001` is decoded as a signed 64-bit integer
- **THEN** the value is -1

#### Scenario: Zero byte after the digits
- **WHEN** `0x1` followed by `00` is decoded
- **THEN** the value is 1

#### Scenario: Zero byte between digits
- **WHEN** `31 00 32` is decoded
- **THEN** decoding returns `codec::invalid_character`

#### Scenario: Prefix without digits
- **WHEN** `0x` followed by `00` is decoded
- **THEN** decoding returns `codec::invalid_format`

### Requirement: ASCII binary integers
`codec::ascii::binary<T, Prefix, Width>` SHALL write a number as binary digits, and a negative one as every bit of its two's complement. It supports the prefix policies `none`, `lower` (`0b`), and `upper` (`0B`). Decoding accepts one or more digits, whose value MUST fit the bits of `T`, and `0x00` only after them.

#### Scenario: Negative value
- **WHEN** -42 is encoded as a 16-bit integer with the lower prefix
- **THEN** the text is `0b1111111111010110`, and it decodes to -42

#### Scenario: Different width
- **WHEN** the output is one byte shorter or longer than the text
- **THEN** encoding returns `codec::output_buffer_too_small` for the shorter one and leaves it unchanged, and returns the size of the text for the longer one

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
- **THEN** decoding returns `codec::value_out_of_range`

#### Scenario: Different prefix
- **GIVEN** a codec with the lower prefix
- **WHEN** a text with `0B` is decoded
- **THEN** decoding returns `codec::invalid_format`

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
- **THEN** encoding returns `codec::output_buffer_too_small`

#### Scenario: Unsupported parameters
- **WHEN** the format is `hex` or the precision is negative
- **THEN** the declaration is rejected at compile time

### Requirement: ASCII floating-point input
`floating_point` decoding SHALL follow `std::from_chars` in the selected format and accept infinity and NaN. It accepts `0x00` only after the text and MUST reject values outside the range of `T`. NaN payload bits are not preserved.

#### Scenario: Format is enforced
- **GIVEN** the `fixed` format
- **WHEN** `1e3` is decoded
- **THEN** decoding returns `codec::invalid_character`

#### Scenario: Special values
- **WHEN** `inf`, `-INFINITY`, or `nan` is decoded
- **THEN** the value is infinity, negative infinity, or NaN

#### Scenario: Value outside the type
- **WHEN** `1e1000` is decoded
- **THEN** decoding returns `codec::value_out_of_range`

#### Scenario: Zero byte inside the text
- **WHEN** `31 00 32 00` is decoded
- **THEN** decoding returns `codec::invalid_character`

### Requirement: Output that is too short
An ASCII codec SHALL return `codec::output_buffer_too_small` whenever its output cannot hold the representation, also when the output is empty. The output is then unspecified, unless the codec promises to leave it unchanged.

#### Scenario: Empty output
- **WHEN** a number, or a text of one character, is encoded into zero bytes with any ASCII codec
- **THEN** encoding returns `codec::output_buffer_too_small`

#### Scenario: One byte missing
- **WHEN** `-42` is encoded into two bytes with `decimal`
- **THEN** encoding returns `codec::output_buffer_too_small`

### Requirement: Failed field conversion
`decode` of a field SHALL return the error that parsing reports for the same value bytes. `encode` MUST return the error of the codec for a `value`, a `length`, and a `checksum`, `field::invalid_length` for a size that the number type of the length cannot hold, `field::invalid_enum` for a value without a case, and `field::invalid_size` for `bytes` that do not have their fixed size.

#### Scenario: Bytes that a field rejects
- **WHEN** a marker, an `enumeration`, a decimal `length`, and a decimal `checksum` decode the byte `x`, which fits none of them
- **THEN** they return the error of that marker, `field::invalid_enum`, and twice `codec::invalid_character`

#### Scenario: Value without a case
- **WHEN** an `enumeration` with the values 1 and 2 encodes 3
- **THEN** it returns `field::invalid_enum`

#### Scenario: Size beyond the length
- **WHEN** a one-byte binary `length` encodes 256, or a two-digit decimal one encodes 100
- **THEN** the first returns `field::invalid_length`, and the second `codec::output_buffer_too_small`

#### Scenario: Checksum beyond its field
- **WHEN** a two-digit decimal `checksum` encodes 100
- **THEN** it returns `codec::output_buffer_too_small`

#### Scenario: Bytes of another size
- **WHEN** `bytes<size::fixed<4>>` encode two or five bytes
- **THEN** both return `field::invalid_size`, because the library invents no padding for them

#### Scenario: Value longer than its field
- **WHEN** a `text` of five characters is encoded with the size `fixed<4>` into eight bytes
- **THEN** encoding returns `codec::output_buffer_too_small`, and the bytes behind the field are unchanged

### Requirement: Room for a field
`encode` of a field SHALL return `field::output_buffer_too_small` if `output` has no room for a marker, a case, `bytes`, or the width that a size policy or an `encoded_size` states. For such a width, this MUST be reported before a value that the codec cannot write, and the output stays unchanged.

#### Scenario: Output too small
- **WHEN** a two-byte marker, a two-byte case, and two bytes of `bytes` are each encoded into one byte
- **THEN** each returns `field::output_buffer_too_small`

#### Scenario: Output smaller than a fixed field
- **WHEN** a `value`, an `enumeration`, a `length`, and a `checksum` of at least two bytes are each encoded into one byte
- **THEN** each returns `field::output_buffer_too_small` and leaves the output unchanged

#### Scenario: Binary value with too little room
- **WHEN** a 16-bit `integer_be` value of an open size encodes 5 into one byte
- **THEN** encoding returns `field::output_buffer_too_small` and leaves the output unchanged, instead of writing a narrower number

#### Scenario: Text with too little room
- **WHEN** a `text` of three characters with the size `implicit` is encoded into two bytes
- **THEN** encoding returns `codec::output_buffer_too_small`, the error of the codec

#### Scenario: Neither room nor a possible value
- **WHEN** a two-digit `length`, a two-digit size prefix, and a two-digit `checksum`, all with a decimal 8-bit codec, encode 100 into one byte, and the first two also encode 300
- **THEN** each returns `field::output_buffer_too_small`

### Requirement: Conversion of a size prefix
`size::dynamic<N, Codec>` SHALL provide static functions `decode(bytes)` and `encode(size, output)` for its prefix. `encode` writes exactly `N` bytes, like a `length`. Both return an error of the codec unchanged. `encode` returns `field::invalid_length` for a size that the number type of the codec cannot hold, and `decode` for one that is too large for `std::size_t` together with the prefix. Without room for the prefix, `encode` returns `field::output_buffer_too_small`.

#### Scenario: Prefix in both directions
- **GIVEN** a two-byte prefix with a 16-bit `integer_be`, and a three-byte one with a decimal codec
- **WHEN** 258 is encoded with the first one and 5 with the second one, each into four bytes
- **THEN** encoding writes `01 02` and `35 00 00`, leaves the bytes behind them unchanged, and decoding returns 258 and 5

#### Scenario: Size beyond the prefix
- **WHEN** a one-byte binary prefix encodes 256, or a two-digit decimal one encodes 100
- **THEN** the first returns `field::invalid_length`, and the second `codec::output_buffer_too_small`

#### Scenario: Output smaller than the prefix
- **WHEN** a two-byte prefix is encoded into one byte
- **THEN** encoding returns `field::output_buffer_too_small`

#### Scenario: Unusable prefix bytes
- **WHEN** a one-character decimal prefix decodes `x`, or an eight-byte binary one decodes eight bytes `FF`
- **THEN** the first returns `codec::invalid_character`, and the second `field::invalid_length`

## ADDED Requirements

### Requirement: Errors of a codec
The error type of `decode` and `encode` MUST convert to `polyglot::error` and MUST NOT be a bare enumeration. A library codec SHALL use `elib::error<err::codec>`, so it cannot return an error of another module. A codec of the application MAY use `elib::error` of its own enumeration, or `polyglot::error` to return errors of several modules.

#### Scenario: [compile-check] Error type of an own codec
- **WHEN** a `value`, a `length`, a `checksum`, or a size prefix uses a codec whose `decode` and `encode` return `elib::error` of an enumeration of the application, or `polyglot::error`
- **THEN** the declaration is valid
