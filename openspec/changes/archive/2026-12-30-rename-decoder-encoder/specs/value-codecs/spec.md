# Spec Delta

## MODIFIED Requirements

### Requirement: Value bytes only
The framing layer SHALL pass a codec only the value bytes, without prefixes, terminators, or enclosure markers. It MUST NOT reorder bytes.

#### Scenario: Prefixed and terminated values
- **GIVEN** a one-byte codec behind a one-byte prefix and another before a comma terminator
- **WHEN** the decoder receives `01 20 30 2C`
- **THEN** the values are 0x20 and 0x30

### Requirement: Field conversion
`bytes`, `value`, `enumeration`, and every framing field SHALL provide static functions `decode(bytes)` and `encode(value, output)`, which work without a decoder. A marker has no value, so its `decode` only checks the bytes, and its `encode(output)` writes its sequence. Both functions handle the value bytes only, without prefixes, terminators, enclosures, and escapes. Under `size::fixed<N>`, the caller MUST give `decode` exactly `N` bytes.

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
