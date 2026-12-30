# schema-model Specification

## Purpose

Defines how a frame is described at compile time: its fields, elements, local names, and composition, and when a description is rejected.

## Requirements

### Requirement: Frame field order
`frame<Fields...>` SHALL describe its top-level fields in wire order. It MUST contain at least one member, and every member MUST be a `field<Id, Element>`, `contents`, or a framing field: `start`, `stop`, `delimiter`, `length`, or `checksum`.

#### Scenario: Fields follow the wire
- **GIVEN** a frame with `start<2>`, two bytes of `bytes`, a one-byte `value`, and `stop<3>`
- **WHEN** the decoder receives `02 41 42 09 03`
- **THEN** `bytes` holds `41 42` and the value is 9

#### Scenario: [compile-check] Framing fields alone
- **WHEN** a frame contains only a `start` field
- **THEN** the schema is valid

#### Scenario: Empty frame
- **WHEN** a frame has no members
- **THEN** the schema is rejected at compile time

#### Scenario: Unwrapped element
- **WHEN** a frame contains `bytes<size::fixed<1>>` without a `field` around it
- **THEN** the schema is rejected at compile time

#### Scenario: Message outside contents
- **WHEN** a frame contains a `content` without `contents` around it
- **THEN** the schema is rejected at compile time

### Requirement: Schema without data
A schema SHALL be described by its type alone. An object of a frame, a field, an element, a message, or `contents` MUST NOT hold data, neither settings nor parsed values.

#### Scenario: [compile-check] Empty schema types
- **WHEN** a frame with every framing field, a `bytes`, a `value`, an `enumeration`, a `tuple`, a `list`, and `contents` is examined
- **THEN** the frame and each of its members are empty types

### Requirement: Field naming
`field<Id, Element>` SHALL give an element a local name. It MUST NOT add wire bytes or parsing behavior of its own.

#### Scenario: Named element has the wire size of the element
- **GIVEN** a frame whose only member is `field<1, bytes<size::fixed<1>>>`
- **WHEN** the decoder receives one byte
- **THEN** it consumes that byte and delivers the frame

### Requirement: Element kinds
The schema SHALL offer five element kinds: opaque `bytes`, codec-decoded `value`, preset `enumeration`, heterogeneous `tuple`, and repeated `list`. Every element MUST declare a size policy, and `tuple` and `list` MUST also declare a split policy. There is no default policy.

#### Scenario: Bytes without a size policy
- **WHEN** a field uses `bytes<>`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Framing field as an element
- **WHEN** a `field` wraps a `stop` marker
- **THEN** the declaration is rejected

### Requirement: Container composition
Containers SHALL nest to any depth. A `tuple` MUST have at least one member, and its members MUST be `field` descriptions, with or without the marker `optional`. A `list` repeats one unwrapped element, so its repetitions have no IDs.

#### Scenario: Nested tuples
- **GIVEN** a tuple that holds a two-byte tuple followed by a one-byte value
- **WHEN** the decoder receives `41 42 09`
- **THEN** the inner tuple holds `41 42` and the outer value is 9

#### Scenario: Tuple without members
- **WHEN** a tuple declares no members
- **THEN** the declaration is rejected at compile time

#### Scenario: [compile-check] Named list element
- **WHEN** a list repeats a `field`
- **THEN** the declaration is rejected

### Requirement: Local field IDs
IDs SHALL be unique among the immediate `field` members of one `frame`, `tuple`, or `content`, whatever their element kinds. A `content` MUST NOT reuse an ID of its `frame`, because both are read through one scope. Other separate scopes, including two `content`s, MAY reuse an ID, and IDs of different types never collide.

#### Scenario: Duplicate ID in a frame
- **WHEN** two members of one frame use the ID 1
- **THEN** the schema is rejected at compile time

#### Scenario: Duplicate ID in a tuple
- **WHEN** two members of one tuple use the ID 1
- **THEN** the schema is rejected at compile time

#### Scenario: Duplicate ID in a message
- **WHEN** two members of one `content` use the ID 1
- **THEN** the schema is rejected at compile time

#### Scenario: ID shared by a header and a message
- **WHEN** a frame field and a member of one of its messages use the ID 1
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] ID shared by two messages
- **WHEN** two messages of one frame each have a member with the ID 1
- **THEN** the schema is valid

#### Scenario: Reused ID in a nested scope
- **GIVEN** a frame field with the ID 1 that holds a tuple whose member also has the ID 1
- **WHEN** the frame is parsed
- **THEN** each field is reached through its own scope

#### Scenario: [compile-check] IDs of different types
- **WHEN** two members of one frame use the IDs `0` and `0u`
- **THEN** the schema is valid

### Requirement: List capacity
`list<Element, MinNum, MaxNum, ...>` SHALL use `MaxNum` as both its count limit and its storage capacity. `MaxNum` MUST be positive and `MinNum` MUST NOT exceed it. `MinNum == 0` permits an empty list.

#### Scenario: Zero capacity
- **WHEN** a list declares `MaxNum` as 0
- **THEN** the declaration is rejected at compile time

#### Scenario: Reversed limits
- **WHEN** a list declares `MinNum` as 2 and `MaxNum` as 1
- **THEN** the declaration is rejected at compile time

#### Scenario: Empty list
- **GIVEN** a list with `MinNum` 0 and a one-byte size prefix
- **WHEN** the decoder receives a prefix of zero
- **THEN** the list has no elements

### Requirement: Caller-owned storage
Parsing SHALL NOT use the heap or copy payload bytes. The decoder MUST own fixed storage for the values of all fields and their descendants, with room for `MaxNum` elements in every list.

#### Scenario: Bytes refer to the input
- **WHEN** a frame with `bytes` fields of every size policy is parsed
- **THEN** each span points into the input, and the input is unchanged

#### Scenario: [compile-check] List storage
- **WHEN** a list has `MaxNum` 4
- **THEN** its storage is an array of four results

### Requirement: Compile-time structure validation
An invalid schema SHALL be rejected at compile time, by its declarations or by `check::validate_structure`. The decoder relies on that and MUST check only facts that arrive on the wire.

#### Scenario: Invalid nested element
- **GIVEN** a frame field that holds a three-byte tuple of two one-byte members
- **WHEN** the frame structure is validated
- **THEN** compilation fails with a diagnostic that names the violated rule

#### Scenario: [compile-check] Valid composition
- **WHEN** the structure of a valid frame with nested containers is validated
- **THEN** compilation succeeds

### Requirement: Frame contents
`contents<Messages...>` SHALL list the messages that a frame can carry at one position; a received frame carries exactly one of them. It MUST list at least one `content` and appear only directly in a `frame`, at most once.

#### Scenario: Header and trailer around the message
- **GIVEN** a frame with `start<2>`, a one-byte command, `contents`, and `stop<3>`, where command 1 selects two bytes of `bytes`
- **WHEN** the decoder receives `02 01 41 42 03`
- **THEN** the message holds `41 42`, and the frame occupies five bytes

#### Scenario: Two lists of messages
- **WHEN** a frame has two `contents`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Empty list of messages
- **WHEN** a frame uses `contents<>`
- **THEN** the declaration is rejected

#### Scenario: [compile-check] Contents as an element
- **WHEN** a `field`, a `tuple`, or a `list` holds `contents`
- **THEN** the declaration is rejected

### Requirement: Message content
`content<MatchPolicy, Fields...>` SHALL describe one message as a sequence of `field` descriptions in wire order. It adds no wire bytes of its own and MAY have no fields. It MUST NOT hold framing fields. A frame MUST have at least one other member if any of its messages has no fields.

#### Scenario: Message without fields
- **GIVEN** a one-byte command, `contents` with an empty message for command 1, and `stop<3>`
- **WHEN** the decoder receives `01 03`
- **THEN** it consumes both bytes and delivers the empty message

#### Scenario: Frame that could be empty
- **WHEN** a frame holds only `contents`, and one of its messages has no fields
- **THEN** the schema is rejected at compile time, because the frame could occupy no bytes

#### Scenario: [compile-check] Framing field in a message
- **WHEN** a `content` holds a `length`
- **THEN** the declaration is rejected

### Requirement: Message storage
The decoder SHALL own storage for one message of `contents` at a time, large enough for any listed message, and MUST NOT use the heap.

#### Scenario: [compile-check] Shared storage
- **WHEN** `contents` lists two messages, each with a list of 64 elements
- **THEN** its storage is smaller than that of the two messages together

### Requirement: Optional fields
`optional<Field>` SHALL mark a `field` whose position may be missing at the end of a tuple. The field keeps its ID and its element, and the marker adds no bytes. It MUST stand directly in a tuple with `split::delimited`, and no field without the marker may follow it. Every field of a tuple MAY have the marker. `check::validate_structure` SHALL reject a tuple that violates this, at any depth.

#### Scenario: [compile-check] Optional fields at the end
- **WHEN** a comma-delimited tuple has a field without the marker and two optional ones, or only optional ones
- **THEN** the schema is valid, and the tuple and its members are empty types

#### Scenario: Required field behind an optional one
- **WHEN** a field without the marker follows an optional one in a comma-delimited tuple
- **THEN** the schema is rejected at compile time

#### Scenario: Optional field without separators
- **WHEN** a tuple with `split::implicit` has an optional field
- **THEN** the schema is rejected at compile time

#### Scenario: Misplaced marker further in
- **WHEN** a tuple with a field without the marker behind an optional one is the element of a list, or stands in a message
- **THEN** the schema is rejected at compile time

#### Scenario: Optional field in a frame
- **WHEN** an optional field stands directly in a `frame`
- **THEN** the schema is rejected at compile time

#### Scenario: Optional field in a message
- **WHEN** an optional field stands directly in a `content`
- **THEN** the schema is rejected at compile time

#### Scenario: Marker without a field
- **WHEN** `optional` marks an element without a `field`, or another `optional`
- **THEN** the declaration is rejected at compile time

#### Scenario: Duplicate ID of an optional field
- **WHEN** an optional field has the ID of another field of its tuple
- **THEN** the schema is rejected at compile time
