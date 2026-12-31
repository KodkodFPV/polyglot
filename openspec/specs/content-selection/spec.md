# content-selection Specification

## Purpose

Defines how the decoder decides which of the messages listed in a frame's `contents` a received frame carries: match policies, their order, and unknown messages.

## Requirements

### Requirement: Selection by header
Once the fields before `contents` are parsed, the decoder SHALL select the first `content`, in the order of `contents`, whose match policy holds. Selection reads only those fields, never the bytes of `contents`.

#### Scenario: Key selects the message
- **GIVEN** a one-byte command, where 1 selects two one-byte values and 2 selects one two-byte little-endian value
- **WHEN** the decoder receives `01 05 06` and then `02 05 06`
- **THEN** the first frame delivers the values 5 and 6, and the second delivers 1541

#### Scenario: First match wins
- **GIVEN** a `content` for class 1 and ID 7, followed by a `content` for class 1
- **WHEN** frames with the class and ID `01 07` and `01 03` are parsed
- **THEN** the first frame selects the first `content`, and the second frame selects the second

#### Scenario: Every split of a frame
- **GIVEN** a frame with a length, a command, `contents`, and a stop
- **WHEN** any proper prefix of a frame is parsed, and then the whole frame
- **THEN** each prefix returns `decoder::frame_not_ready`, and the last call delivers the selected message once

### Requirement: No fallback
The decoder SHALL parse only the selected `content`. If its fields are invalid, the call returns their error and MUST NOT try another `content`.

#### Scenario: Invalid selected message
- **GIVEN** a `content` for command 1 that holds an enum whose only case is `A`, followed by a `match::always` content with one byte
- **WHEN** the decoder receives `01 58`
- **THEN** parsing returns `field::invalid_enum`, and the callback does not run

### Requirement: Equals policy
`match::equals<Id, Value>` SHALL hold when the frame field with that ID has that value. The field MUST be a `value` or `enumeration` directly in the frame, before `contents`, and hold an integral or enumeration type. The field MUST be able to hold the value: its type represents the value exactly, and an `enumeration` declares a case for it.

#### Scenario: Text key
- **GIVEN** an `enumeration` terminated by `:` with cases for `+CSQ` and `+CREG`, and a `content` for each
- **WHEN** the decoder receives a frame with `+CREG:`
- **THEN** it selects the `content` of the `+CREG` case

#### Scenario: Unknown key field
- **WHEN** a policy names an ID that no frame field has, including an ID used only inside a `content`
- **THEN** the schema is rejected at compile time

#### Scenario: Key after the contents
- **WHEN** a policy names a field that follows `contents`
- **THEN** the schema is rejected at compile time

#### Scenario: Key without a comparable value
- **WHEN** a policy names a `bytes`, `tuple`, or `list` field
- **THEN** the schema is rejected at compile time

#### Scenario: Key of another type
- **WHEN** a policy names a `value` of a floating-point or class type
- **THEN** the schema is rejected at compile time

#### Scenario: Impossible value
- **WHEN** a policy compares a `std::uint8_t` field with 300, or an `enumeration` with a value that has no case
- **THEN** the schema is rejected at compile time

### Requirement: All policy
`match::all<Conditions...>` SHALL hold when every one of its conditions holds. It MUST list at least one condition, each MUST be a `match::equals`, and no two may name the same field.

#### Scenario: Two header fields
- **GIVEN** a `content` that requires class 1 and ID 7, and no other `content`
- **WHEN** frames with the class and ID `01 07`, `01 03`, and `02 07` are parsed
- **THEN** only the first frame selects it

#### Scenario: Repeated field
- **WHEN** one `match::all` compares the same field twice
- **THEN** the declaration is rejected at compile time

#### Scenario: [compile-check] Empty condition list
- **WHEN** a `content` uses `match::all<>`
- **THEN** the declaration is rejected

### Requirement: Always policy
`match::always` SHALL hold for every frame. A `content` without a match policy MUST be rejected, so that a message never matches everything by omission.

#### Scenario: Unknown message is delivered
- **GIVEN** a `length` over `contents` that ends with a `match::always` content of `bytes<size::implicit>`
- **WHEN** the input holds a frame with an unlisted command followed by a frame with a listed one
- **THEN** the first call delivers the raw bytes and returns the size of its frame, and the next call delivers the listed message

#### Scenario: [compile-check] Missing policy
- **WHEN** a `content` starts with a `field`
- **THEN** the declaration is rejected

### Requirement: Unknown message
When no `content` matches, parsing SHALL return `decoder::unknown_content` as soon as the fields before `contents` are parsed. The callback MUST NOT run, and later fields, including a checksum, are not examined.

#### Scenario: Unlisted key
- **GIVEN** a one-byte command, `contents` for commands 1 and 2 only, and a checksum
- **WHEN** only the command byte `09` has arrived
- **THEN** parsing returns `decoder::unknown_content`

#### Scenario: Unlisted enum key
- **GIVEN** an `enumeration` command and a `match::always` content
- **WHEN** the command bytes match no case
- **THEN** parsing returns `field::invalid_enum`, because the header is invalid before selection

### Requirement: Unreachable messages
A `content` SHALL be rejected at compile time when all conditions of an earlier `content` are among its own, because the earlier one always wins. `match::always` has no conditions, so nothing may follow it. A partial overlap is allowed.

#### Scenario: Repeated key
- **WHEN** two `content`s require command 1
- **THEN** the schema is rejected at compile time

#### Scenario: General before specific
- **WHEN** a `content` for class 1 precedes a `content` for class 1 and ID 7
- **THEN** the schema is rejected at compile time

#### Scenario: Always before another message
- **WHEN** a `match::always` content is not the last one
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Keys of different constant types
- **WHEN** a `content` that requires a signed 64-bit field to be `-1` precedes one that requires `4294967295u`
- **THEN** the schema is valid, because the conditions differ in value

#### Scenario: [compile-check] Partial overlap
- **WHEN** a `content` for class 1 precedes a `content` for ID 7
- **THEN** the schema is valid
