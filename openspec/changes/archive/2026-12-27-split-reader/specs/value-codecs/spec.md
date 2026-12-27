# value-codecs Specification

## ADDED Requirements

### Requirement: Field conversion
`bytes`, `value`, `enumeration`, and every framing field SHALL provide static functions `decode(bytes)` and `encode(value, output)`, which work without a parser. A marker has no value, so its `decode` only checks the bytes, and its `encode(output)` writes its sequence. Both functions handle the value bytes only, without prefixes, terminators, enclosures, and escapes. Under `size::fixed<N>`, the caller MUST give `decode` exactly `N` bytes.

#### Scenario: Value in both directions
- **GIVEN** a two-byte `value` with a 16-bit `integer_be`
- **WHEN** 258 is encoded into two bytes, and the result is decoded
- **THEN** the bytes are `01 02`, and the value is 258

#### Scenario: Bytes in both directions
- **GIVEN** `bytes<size::to_region_end>`
- **WHEN** `41 42` is encoded into two bytes, and the result is decoded
- **THEN** the decoded span refers to these two bytes

#### Scenario: Case in both directions
- **GIVEN** an `enumeration` with the cases `A` for 1 and `OK` for 2 under `size::to_region_end`
- **WHEN** 2 is encoded into two bytes, and the result is decoded
- **THEN** the bytes are `4F 4B`, and the value is 2

#### Scenario: Length and checksum
- **GIVEN** a `length` with a two-digit decimal codec and a one-byte binary `checksum`
- **WHEN** 42 is encoded and decoded with each
- **THEN** the bytes are `34 32` and `2A`, and both values are 42

#### Scenario: Field with a name
- **WHEN** `decode` and `encode` are called on a `field<Id, Element>`
- **THEN** they are those of its element

### Requirement: Output of a field
`encode` of a field SHALL write at the start of `output`, return how many bytes it wrote, and MUST NOT change the bytes after them. Under `size::fixed<N>`, these are always `N` bytes: `encode` gives its codec exactly this width and fills the bytes behind the value with zeros. A codec that may write fewer bytes there MUST accept such zeros. Under other policies, a `value` takes the `encoded_size` of its codec, if there is one.

#### Scenario: Markers
- **WHEN** `start<0xAA, 0x55>`, `stop<0x03>`, and `delimiter<0x0D, 0x0A>` are each encoded into three bytes
- **THEN** each writes its sequence, returns its size, and leaves the bytes after it unchanged

#### Scenario: Case shorter than the field
- **GIVEN** an `enumeration` with the case `OK` for 2 under `size::fixed<4>`
- **WHEN** 2 is encoded into six bytes, and the first four are decoded
- **THEN** encoding writes `4F 4B 00 00`, returns 4, and leaves the last two bytes unchanged, and the decoded value is 2

#### Scenario: Number shorter than the field
- **GIVEN** a four-byte `value`, a three-byte `length`, and a three-byte `checksum`, each with a decimal codec
- **WHEN** 42 is encoded with the first one, and 5 with the others
- **THEN** the bytes are `34 32 00 00` and `35 00 00`, and decoding them returns the same values

#### Scenario: Spare output behind a binary value
- **GIVEN** a two-byte `value` with a 16-bit `integer_be`
- **WHEN** 258 is encoded into four bytes
- **THEN** encoding writes `01 02`, returns 2, and leaves the last two bytes unchanged

#### Scenario: Binary value of an open size
- **GIVEN** a `value` with a 16-bit `integer_be` under a `to_region_end`, a terminated, or a dynamic size
- **WHEN** 5 is encoded into four bytes
- **THEN** encoding writes `00 05`, returns 2, and leaves the last two bytes unchanged

#### Scenario: Spare bytes behind raw bytes
- **WHEN** `bytes<size::to_region_end>` encode `41 42` into three bytes
- **THEN** encoding returns 2 and leaves the third byte unchanged

### Requirement: Failed field conversion
`decode` of a field SHALL return the error that parsing reports for the same value bytes. `encode` MUST return the error of the codec for a `value`, `field_invalid_enum` for a value without a case, `field_invalid_length` or `checksum_invalid` if the codec of that field cannot write it, and `field_invalid_size` for `bytes` that do not have their fixed size.

#### Scenario: Bytes that a field rejects
- **WHEN** a marker, an `enumeration`, a decimal `length`, and a decimal `checksum` decode the byte `x`, which fits none of them
- **THEN** they return the error of that marker, `field_invalid_enum`, `field_invalid_length`, and `checksum_invalid`

#### Scenario: Value without a case
- **WHEN** an `enumeration` with the values 1 and 2 encodes 3
- **THEN** it returns `field_invalid_enum`

#### Scenario: Size beyond the length
- **WHEN** a one-byte binary `length` encodes 256, or a two-digit decimal one encodes 100
- **THEN** both return `field_invalid_length`

#### Scenario: Checksum beyond its field
- **WHEN** a two-digit decimal `checksum` encodes 100
- **THEN** it returns `checksum_invalid`

#### Scenario: Bytes of another size
- **WHEN** `bytes<size::fixed<4>>` encode two or five bytes
- **THEN** both return `field_invalid_size`, because the library invents no padding for them

#### Scenario: Value longer than its field
- **WHEN** a `text` of five characters is encoded with the size `fixed<4>` into eight bytes
- **THEN** encoding returns `codec_value_out_of_range`, and the bytes behind the field are unchanged

### Requirement: Room for a field
`encode` of a field SHALL return `codec_value_out_of_range` if `output` has no room for a marker, a case, `bytes`, or the width that a size policy or an `encoded_size` states. For such a width, this MUST be reported before a value that the codec cannot write, and the output stays unchanged.

#### Scenario: Output too small
- **WHEN** a two-byte marker, a two-byte case, and two bytes of `bytes` are each encoded into one byte
- **THEN** each returns `codec_value_out_of_range`

#### Scenario: Output smaller than a fixed field
- **WHEN** a `value`, an `enumeration`, a `length`, and a `checksum` of at least two bytes are each encoded into one byte
- **THEN** each returns `codec_value_out_of_range` and leaves the output unchanged

#### Scenario: Binary value with too little room
- **WHEN** a 16-bit `integer_be` value of an open size encodes 5 into one byte
- **THEN** encoding returns `codec_value_out_of_range` and leaves the output unchanged, instead of writing a narrower number

#### Scenario: Neither room nor a possible value
- **WHEN** a two-digit `length`, a two-digit size prefix, and a two-digit `checksum`, all with a decimal 8-bit codec, encode 100 into one byte, and the first two also encode 300
- **THEN** each returns `codec_value_out_of_range`

### Requirement: Conversion of a size prefix
`size::dynamic<N, Codec>` SHALL provide static functions `decode(bytes)` and `encode(size, output)` for its prefix. `encode` writes exactly `N` bytes, like a `length`. Both return `field_invalid_length` for a size that the prefix cannot state, and `decode` also for one that is too large for `std::size_t` together with the prefix. Without room for the prefix, `encode` returns `codec_value_out_of_range`.

#### Scenario: Prefix in both directions
- **GIVEN** a two-byte prefix with a 16-bit `integer_be`, and a three-byte one with a decimal codec
- **WHEN** 258 is encoded with the first one and 5 with the second one, each into four bytes
- **THEN** encoding writes `01 02` and `35 00 00`, leaves the bytes behind them unchanged, and decoding returns 258 and 5

#### Scenario: Size beyond the prefix
- **WHEN** a one-byte binary prefix encodes 256, or a two-digit decimal one encodes 100
- **THEN** both return `field_invalid_length`

#### Scenario: Output smaller than the prefix
- **WHEN** a two-byte prefix is encoded into one byte
- **THEN** encoding returns `codec_value_out_of_range`

#### Scenario: Unusable prefix bytes
- **WHEN** a one-character decimal prefix decodes `x`, or an eight-byte binary one decodes eight bytes `FF`
- **THEN** both return `field_invalid_length`
