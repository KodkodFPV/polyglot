# framing-fields Specification

## Purpose

Defines the fields that frame a message: start, stop, and delimiter markers, the length and checksum fields, and the ranges that the last two cover.

## Requirements

### Requirement: Framing field placement
Framing fields SHALL appear only directly in a `frame`, at most one of each kind. `start` MUST be the first field, `delimiter` the last, and `stop` the last before an optional `delimiter`. Every kind is optional.

#### Scenario: Repeated kind
- **WHEN** a frame has two `start`, `stop`, `delimiter`, `length`, or `checksum` fields
- **THEN** the schema is rejected at compile time

#### Scenario: Misplaced marker
- **WHEN** a field precedes `start`, follows `delimiter`, or stands between `stop` and `delimiter`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Every kind together
- **WHEN** a frame has `start`, `length`, two fields, `checksum`, `stop`, and `delimiter` in this order
- **THEN** the schema is valid

#### Scenario: [compile-check] Framing field in a tuple
- **WHEN** a tuple contains a `stop` marker
- **THEN** the declaration is rejected

### Requirement: Marker sequences
`start`, `stop`, and `delimiter` SHALL each match a nonempty byte sequence. A mismatch returns `field::invalid_start`, `field::invalid_stop`, or `field::invalid_delimiter`.

#### Scenario: Markers match
- **GIVEN** `start<0xAA, 0x55>`, a one-byte field, `stop<0x03>`, and `delimiter<0x0D, 0x0A>`
- **WHEN** the decoder receives `AA 55 41 03 0D 0A`
- **THEN** it consumes six bytes

#### Scenario: Wrong marker
- **GIVEN** the same frame
- **WHEN** the start, the stop, or the delimiter has one wrong byte
- **THEN** parsing returns the error of that marker

#### Scenario: [compile-check] Empty marker
- **WHEN** a marker has no bytes
- **THEN** the declaration is rejected

### Requirement: Framing ranges
`From` and `To` SHALL be inclusive, zero-based positions of top-level frame fields, not IDs. Both MUST lie inside the frame, and `From` MUST NOT follow `To`. A container is one position, and a range covers its complete wire representation, including prefixes and terminators. `contents` is also one position, and a range covers all fields of the message it carries.

#### Scenario: Position outside the frame
- **WHEN** `From` or `To` of a `length` or `checksum` names a position that does not exist
- **THEN** the schema is rejected at compile time

#### Scenario: Reversed range
- **WHEN** `From` is greater than `To`
- **THEN** the declaration is rejected at compile time

#### Scenario: Physical bytes in a range
- **GIVEN** a `length` over a prefixed field and a comma-terminated field
- **WHEN** the decoder receives `05 02 41 42 43 2C`
- **THEN** the length is valid, because it counts the prefix and the terminator

#### Scenario: Value bytes only
- **GIVEN** the same frame
- **WHEN** the length states only the three value bytes
- **THEN** parsing returns `field::invalid_length`

#### Scenario: Messages with different field counts
- **GIVEN** a one-byte `length` over `contents`, a one-byte command outside that range, `contents`, and an 8-bit sum over all three, where command 1 selects one one-byte field and command 2 selects three
- **WHEN** the decoder receives `01 01 05 07` and then `03 02 05 06 07 17`
- **THEN** both frames are valid

### Requirement: Length field
`length<From, To, N, Codec>` SHALL hold the physical wire size of its range as an `N`-byte encoded count. The range MAY include the `length` field itself and the markers. The codec MUST decode an unsigned type and accept the width `N`.

#### Scenario: Whole frame
- **GIVEN** a `length` whose range is the complete five-byte frame
- **WHEN** the decoder receives `02 05 41 41 03`
- **THEN** the length is valid

#### Scenario: Undecodable length
- **GIVEN** a one-character decimal length
- **WHEN** its byte is `x`
- **THEN** parsing returns `codec::invalid_character`, the error of the codec

#### Scenario: Signed length codec
- **WHEN** the codec decodes a signed type
- **THEN** the declaration is rejected at compile time

### Requirement: Length as a bound
Once a `length` is decoded, the end of its range SHALL be a hard bound for every later field that it covers, whatever that field's size policy. The range MUST end exactly at that bound.

#### Scenario: Prefix that crosses the bound
- **GIVEN** a `length` over one field with a one-byte prefix
- **WHEN** the decoder receives `02 05`
- **THEN** parsing returns `field::invalid_length` at once

#### Scenario: Terminator beyond the bound
- **GIVEN** a `length` over one zero-terminated field
- **WHEN** the decoder receives `01 41`
- **THEN** parsing returns `decoder::invalid_terminator` at once, because another byte cannot extend the field

#### Scenario: Range shorter than stated
- **GIVEN** a `length` over one two-byte field
- **WHEN** the length states three bytes
- **THEN** parsing returns `field::invalid_length` as soon as the field ends

### Requirement: Checksum field
`checksum<T, N, From, To, Codec, Calculate>` SHALL compare its `N`-byte decoded value with `Calculate` over the physical bytes of its range. The range MUST NOT include the `checksum` field, which may precede or follow it. A mismatch returns `field::invalid_checksum`, and an undecodable checksum the error of its codec.

#### Scenario: Checksum after its range
- **GIVEN** a two-byte field followed by an 8-bit sum over it
- **WHEN** the decoder receives `41 42 83`
- **THEN** the frame is valid

#### Scenario: Checksum before its range
- **GIVEN** an 8-bit sum followed by the two-byte field that it covers
- **WHEN** the decoder receives `83 41 42`
- **THEN** the frame is valid

#### Scenario: Wrong checksum
- **WHEN** the received checksum differs from the calculated one
- **THEN** parsing returns `field::invalid_checksum`

#### Scenario: Undecodable checksum
- **GIVEN** a one-character decimal checksum
- **WHEN** its byte is `x`
- **THEN** parsing returns `codec::invalid_character`

#### Scenario: Range with the checksum itself
- **WHEN** the range of a `checksum` includes its own position
- **THEN** the schema is rejected at compile time
