# Spec Delta

## MODIFIED Requirements

### Requirement: Field conversion
`bytes`, `value`, `enumeration`, and every framing field SHALL provide static functions `decode(bytes)` and `encode(value, output)`, which work without a parser. A marker has no value, so its `decode` only checks the bytes, and its `encode(output)` writes its sequence. Both functions handle the value bytes only, without prefixes, terminators, enclosures, and escapes. Under `size::fixed<N>`, the caller MUST give `decode` exactly `N` bytes.

#### Scenario: Value in both directions
- **GIVEN** a two-byte `value` with a 16-bit `integer_be`
- **WHEN** 258 is encoded into two bytes, and the result is decoded
- **THEN** the bytes are `01 02`, and the value is 258

#### Scenario: Bytes in both directions
- **GIVEN** `bytes<size::implicit>`
- **WHEN** `41 42` is encoded into two bytes, and the result is decoded
- **THEN** the decoded span refers to these two bytes

#### Scenario: Case in both directions
- **GIVEN** an `enumeration` with the cases `A` for 1 and `OK` for 2 under `size::implicit`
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
- **GIVEN** a `value` with a 16-bit `integer_be` under a `size::implicit`, a terminated, or a dynamic size
- **WHEN** 5 is encoded into four bytes
- **THEN** encoding writes `00 05`, returns 2, and leaves the last two bytes unchanged

#### Scenario: Spare bytes behind raw bytes
- **WHEN** `bytes<size::implicit>` encode `41 42` into three bytes
- **THEN** encoding returns 2 and leaves the third byte unchanged
