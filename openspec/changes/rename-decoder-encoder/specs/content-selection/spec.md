# Spec Delta

## MODIFIED Requirements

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
- **THEN** each prefix returns `frame_not_ready`, and the last call delivers the selected message once

### Requirement: No fallback
The decoder SHALL parse only the selected `content`. If its fields are invalid, the call returns their error and MUST NOT try another `content`.

#### Scenario: Invalid selected message
- **GIVEN** a `content` for command 1 that holds an enum whose only case is `A`, followed by a `match::always` content with one byte
- **WHEN** the decoder receives `01 58`
- **THEN** parsing returns `field_invalid_enum`, and the callback does not run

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
