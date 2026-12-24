# Spec Delta

## Purpose

Defines how the parser decides which of the messages listed in a frame's `Contents` a received frame carries: match policies, their order, unknown messages, and narrowing the list for one call.

## ADDED Requirements

### Requirement: Selection by header
Once the fields before `Contents` are parsed, the parser SHALL select the first `Content`, in the order of `Contents`, whose match policy holds. Selection reads only those fields, never the bytes of `Contents`.

#### Scenario: Key selects the message
- **GIVEN** a one-byte command, where 1 selects two one-byte values and 2 selects one two-byte little-endian value
- **WHEN** the parser receives `01 05 06` and then `02 05 06`
- **THEN** the first frame delivers the values 5 and 6, and the second delivers 1541

#### Scenario: First match wins
- **GIVEN** a `Content` for class 1 and ID 7, followed by a `Content` for class 1
- **WHEN** frames with the class and ID `01 07` and `01 03` are parsed
- **THEN** the first frame selects the first `Content`, and the second frame selects the second

#### Scenario: Every split of a frame
- **GIVEN** a frame with a length, a command, `Contents`, and a stop
- **WHEN** any proper prefix of a frame is parsed, and then the whole frame
- **THEN** each prefix returns `FrameNotReady`, and the last call delivers the selected message once

### Requirement: No fallback
The parser SHALL parse only the selected `Content`. If its fields are invalid, the call returns their error and MUST NOT try another `Content`.

#### Scenario: Invalid selected message
- **GIVEN** a `Content` for command 1 that holds an enum whose only case is `A`, followed by a `match::Always` content with one byte
- **WHEN** the parser receives `01 58`
- **THEN** parsing returns `FieldInvalidEnum`, and the callback does not run

### Requirement: Equals policy
`match::Equals<ID, Value>` SHALL hold when the frame field with that ID has that value. The field MUST be a `Value` or `Enum` directly in the frame, before `Contents`. The field MUST be able to hold the value: its type represents the value exactly, and an `Enum` declares a case for it.

#### Scenario: Text key
- **GIVEN** an `Enum` terminated by `:` with cases for `+CSQ` and `+CREG`, and a `Content` for each
- **WHEN** the parser receives a frame with `+CREG:`
- **THEN** it selects the `Content` of the `+CREG` case

#### Scenario: Unknown key field
- **WHEN** a policy names an ID that no frame field has, including an ID used only inside a `Content`
- **THEN** the schema is rejected at compile time

#### Scenario: Key after the contents
- **WHEN** a policy names a field that follows `Contents`
- **THEN** the schema is rejected at compile time

#### Scenario: Key without a comparable value
- **WHEN** a policy names a `Bytes`, `Tuple`, or `List` field
- **THEN** the schema is rejected at compile time

#### Scenario: Impossible value
- **WHEN** a policy compares a `std::uint8_t` field with 300, or an `Enum` with a value that has no case
- **THEN** the schema is rejected at compile time

### Requirement: All policy
`match::All<Conditions...>` SHALL hold when every one of its conditions holds. It MUST list at least one condition, each MUST be a `match::Equals`, and no two may name the same field.

#### Scenario: Two header fields
- **GIVEN** a `Content` that requires class 1 and ID 7, and no other `Content`
- **WHEN** frames with the class and ID `01 07`, `01 03`, and `02 07` are parsed
- **THEN** only the first frame selects it

#### Scenario: Repeated field
- **WHEN** one `match::All` compares the same field twice
- **THEN** the declaration is rejected at compile time

#### Scenario: [compile-check] Empty condition list
- **WHEN** a `Content` uses `match::All<>`
- **THEN** the declaration is rejected

### Requirement: Always policy
`match::Always` SHALL hold for every frame. A `Content` without a match policy MUST be rejected, so that a message never matches everything by omission.

#### Scenario: Unknown message is delivered
- **GIVEN** a `Length` over `Contents` that ends with a `match::Always` content of `Bytes<size::ToRegionEnd>`
- **WHEN** the input holds a frame with an unlisted command followed by a frame with a listed one
- **THEN** the first call delivers the raw bytes and returns the size of its frame, and the next call delivers the listed message

#### Scenario: [compile-check] Missing policy
- **WHEN** a `Content` starts with a `Field`
- **THEN** the declaration is rejected

### Requirement: Unknown message
When no `Content` matches, parsing SHALL return `ContentUnknown` as soon as the fields before `Contents` are parsed. The callback MUST NOT run, and later fields, including a checksum, are not examined.

#### Scenario: Unlisted key
- **GIVEN** a one-byte command, `Contents` for commands 1 and 2 only, and a checksum
- **WHEN** only the command byte `09` has arrived
- **THEN** parsing returns `ContentUnknown`

#### Scenario: Unlisted enum key
- **GIVEN** an `Enum` command and a `match::Always` content
- **WHEN** the command bytes match no case
- **THEN** parsing returns `FieldInvalidEnum`, because the header is invalid before selection

### Requirement: Unreachable messages
A `Content` SHALL be rejected at compile time when all conditions of an earlier `Content` are among its own, because the earlier one always wins. `match::Always` has no conditions, so nothing may follow it. A partial overlap is allowed.

#### Scenario: Repeated key
- **WHEN** two `Content`s require command 1
- **THEN** the schema is rejected at compile time

#### Scenario: General before specific
- **WHEN** a `Content` for class 1 precedes a `Content` for class 1 and ID 7
- **THEN** the schema is rejected at compile time

#### Scenario: Always before another message
- **WHEN** a `match::Always` content is not the last one
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Partial overlap
- **WHEN** a `Content` for class 1 precedes a `Content` for ID 7
- **THEN** the schema is valid

### Requirement: Narrowed selection
`process<Content...>()` SHALL consider only the named messages for that call; `process()` considers all of them. The order of `Contents` applies, not the order in the call. Every named type MUST be listed in `Contents`.

#### Scenario: Expected response
- **GIVEN** `Contents` with messages for commands 1 and 2
- **WHEN** a call narrowed to the first message receives a frame with command 2
- **THEN** it returns `ContentUnknown`, and `process()` with the same input delivers the second message

#### Scenario: Order in the call
- **GIVEN** `Contents` with a message for command 1 followed by a `match::Always` message
- **WHEN** a call names the `match::Always` message first and receives command 1
- **THEN** it selects the message for command 1

#### Scenario: Message outside the frame
- **WHEN** a call names a `Content` that the frame does not list, or the frame has no `Contents`
- **THEN** the call does not compile
