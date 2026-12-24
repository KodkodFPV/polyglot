# framing-fields Specification

## Purpose

Defines the fields that frame a message: start, stop, and delimiter markers, the length and checksum fields, and the ranges that the last two cover.

## Requirements

### Requirement: Framing field placement
Framing fields SHALL appear only directly in a `Frame`, at most one of each kind. `Start` MUST be the first field, `Delimiter` the last, and `Stop` the last before an optional `Delimiter`. Every kind is optional.

#### Scenario: Repeated kind
- **WHEN** a frame has two `Start`, `Stop`, `Delimiter`, `Length`, or `Checksum` fields
- **THEN** the schema is rejected at compile time

#### Scenario: Misplaced marker
- **WHEN** a field precedes `Start`, follows `Delimiter`, or stands between `Stop` and `Delimiter`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Every kind together
- **WHEN** a frame has `Start`, `Length`, two fields, `Checksum`, `Stop`, and `Delimiter` in this order
- **THEN** the schema is valid

#### Scenario: [compile-check] Framing field in a tuple
- **WHEN** a tuple contains a `Stop` marker
- **THEN** the declaration is rejected

### Requirement: Marker sequences
`Start`, `Stop`, and `Delimiter` SHALL each match a nonempty byte sequence. A mismatch returns `FieldInvalidStart`, `FieldInvalidStop`, or `FieldInvalidDelimiter`.

#### Scenario: Markers match
- **GIVEN** `Start<0xAA, 0x55>`, a one-byte field, `Stop<0x03>`, and `Delimiter<0x0D, 0x0A>`
- **WHEN** the parser receives `AA 55 41 03 0D 0A`
- **THEN** it consumes six bytes

#### Scenario: Wrong marker
- **GIVEN** the same frame
- **WHEN** the start, the stop, or the delimiter has one wrong byte
- **THEN** parsing returns the error of that marker

#### Scenario: [compile-check] Empty marker
- **WHEN** a marker has no bytes
- **THEN** the declaration is rejected

### Requirement: Framing ranges
`From` and `To` SHALL be inclusive, zero-based positions of top-level frame fields, not IDs. Both MUST lie inside the frame, and `From` MUST NOT follow `To`. A container is one position, and a range covers its complete wire representation, including prefixes and terminators. `Contents` is also one position, and a range covers all fields of the message it carries.

#### Scenario: Position outside the frame
- **WHEN** `From` or `To` of a `Length` or `Checksum` names a position that does not exist
- **THEN** the schema is rejected at compile time

#### Scenario: Reversed range
- **WHEN** `From` is greater than `To`
- **THEN** the declaration is rejected at compile time

#### Scenario: Physical bytes in a range
- **GIVEN** a `Length` over a prefixed field and a comma-terminated field
- **WHEN** the parser receives `05 02 41 42 43 2C`
- **THEN** the length is valid, because it counts the prefix and the terminator

#### Scenario: Value bytes only
- **GIVEN** the same frame
- **WHEN** the length states only the three value bytes
- **THEN** parsing returns `FieldInvalidLength`

#### Scenario: Messages with different field counts
- **GIVEN** a one-byte `Length` over `Contents`, a one-byte command outside that range, `Contents`, and an 8-bit sum over all three, where command 1 selects one one-byte field and command 2 selects three
- **WHEN** the parser receives `01 01 05 07` and then `03 02 05 06 07 17`
- **THEN** both frames are valid

### Requirement: Length field
`Length<From, To, N, Codec>` SHALL hold the physical wire size of its range as an `N`-byte encoded count. The range MAY include the `Length` field itself and the markers. The codec MUST decode an unsigned type and accept the width `N`.

#### Scenario: Whole frame
- **GIVEN** a `Length` whose range is the complete five-byte frame
- **WHEN** the parser receives `02 05 41 41 03`
- **THEN** the length is valid

#### Scenario: Undecodable length
- **GIVEN** a one-character decimal length
- **WHEN** its byte is `x`
- **THEN** parsing returns `FieldInvalidLength`

#### Scenario: Signed length codec
- **WHEN** the codec decodes a signed type
- **THEN** the declaration is rejected at compile time

### Requirement: Length as a bound
Once a `Length` is decoded, the end of its range SHALL be a hard bound for every later field that it covers, whatever that field's size policy. The range MUST end exactly at that bound.

#### Scenario: Prefix that crosses the bound
- **GIVEN** a `Length` over one field with a one-byte prefix
- **WHEN** the parser receives `02 05`
- **THEN** parsing returns `FieldInvalidLength` at once

#### Scenario: Terminator beyond the bound
- **GIVEN** a `Length` over one zero-terminated field
- **WHEN** the parser receives `01 41`
- **THEN** parsing returns `FieldInvalidTerminator` at once, because another byte cannot extend the field

#### Scenario: Range shorter than stated
- **GIVEN** a `Length` over one two-byte field
- **WHEN** the length states three bytes
- **THEN** parsing returns `FieldInvalidLength` as soon as the field ends

### Requirement: Checksum field
`Checksum<T, N, From, To, Codec, Calculate>` SHALL compare its `N`-byte decoded value with `Calculate` over the physical bytes of its range. The range MUST NOT include the `Checksum` field, which may precede or follow it. A mismatch or an undecodable checksum returns `ChecksumInvalid`.

#### Scenario: Checksum after its range
- **GIVEN** a two-byte field followed by an 8-bit sum over it
- **WHEN** the parser receives `41 42 83`
- **THEN** the frame is valid

#### Scenario: Checksum before its range
- **GIVEN** an 8-bit sum followed by the two-byte field that it covers
- **WHEN** the parser receives `83 41 42`
- **THEN** the frame is valid

#### Scenario: Wrong checksum
- **WHEN** the received checksum differs from the calculated one
- **THEN** parsing returns `ChecksumInvalid`

#### Scenario: Undecodable checksum
- **GIVEN** a one-character decimal checksum
- **WHEN** its byte is `x`
- **THEN** parsing returns `ChecksumInvalid`

#### Scenario: Range with the checksum itself
- **WHEN** the range of a `Checksum` includes its own position
- **THEN** the schema is rejected at compile time
