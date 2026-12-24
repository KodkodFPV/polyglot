# Spec Delta

## ADDED Requirements

### Requirement: Fields inside a message
The fields of a `Content` SHALL follow every boundary rule for top-level fields, as if they stood in the frame in place of `Contents`. The schema MUST be valid for each listed message, and each message MAY get its end in a different way.

#### Scenario: Message that ends itself
- **GIVEN** a frame with `Contents` and `Stop<0x03>`, and a message that is `Bytes` with a one-byte size prefix
- **WHEN** the parser receives the message `02 03 41` followed by `03`
- **THEN** the message holds `03 41`, because the stop is checked after it and not searched for

#### Scenario: Message that ends at the marker
- **GIVEN** the same frame with a message that is `Bytes<size::ToRegionEnd>`
- **WHEN** the parser receives the message `41 42` followed by `03`
- **THEN** the message holds `41 42`

#### Scenario: Suffix inside a message
- **GIVEN** a `Length` over `Contents`, and a message with a `ToRegionEnd` field followed by a one-byte field
- **WHEN** the length is 3 and the message bytes are `41 42 55`
- **THEN** the first field holds `41 42` and the second holds `55`

#### Scenario: Message shorter than the length
- **GIVEN** a `Length` over `Contents`, and a message with one two-byte field
- **WHEN** the length states three bytes
- **THEN** parsing returns `FieldInvalidLength`

#### Scenario: Message without a boundary
- **WHEN** a message holds a `ToRegionEnd` field, and the frame has neither a preceding `Length` over `Contents` nor a terminal marker
- **THEN** the schema is rejected at compile time, even if its other messages are valid

#### Scenario: Message too large for the length
- **WHEN** a one-byte binary `Length` covers `Contents`, and one message needs at least 256 bytes
- **THEN** the schema is rejected at compile time

#### Scenario: Terminator in a message contains a scanned marker
- **WHEN** a message before `Stop<0xAA, 0x00>` is a `ToRegionEnd` tuple with an element terminated by `BB AA 00`, and no `Length` covers it
- **THEN** the schema is rejected at compile time

### Requirement: Header fields before contents
`Contents` SHALL NOT count as a field of known wire width, even if all its messages have the same width. A `ToRegionEnd` field before `Contents` therefore needs a `Length` whose range ends before `Contents`.

#### Scenario: Open-ended header field
- **WHEN** a `ToRegionEnd` field precedes `Contents` and only a `Stop` could supply its end
- **THEN** the schema is rejected at compile time

#### Scenario: Header field with its own length
- **GIVEN** a `Length` over a `ToRegionEnd` field, a one-byte command, and `Contents`, where command 1 selects a one-byte field
- **WHEN** the parser receives `02 41 42 01 09`
- **THEN** the header field holds `41 42`, and the message value is 9
