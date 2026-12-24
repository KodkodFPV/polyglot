# schema-model Specification

## Purpose

Defines how a frame is described at compile time: its fields, elements, local names, and composition, and when a description is rejected.

## Requirements

### Requirement: Frame field order
`Frame<Fields...>` SHALL describe its top-level fields in wire order. It MUST contain at least one member, and every member MUST be a `Field<ID, Element>`, `Contents`, or a framing field: `Start`, `Stop`, `Delimiter`, `Length`, or `Checksum`.

#### Scenario: Fields follow the wire
- **GIVEN** a frame with `Start<2>`, two bytes of `Bytes`, a one-byte `Value`, and `Stop<3>`
- **WHEN** the parser receives `02 41 42 09 03`
- **THEN** `Bytes` holds `41 42` and the value is 9

#### Scenario: [compile-check] Framing fields alone
- **WHEN** a frame contains only a `Start` field
- **THEN** the schema is valid

#### Scenario: Empty frame
- **WHEN** a frame has no members
- **THEN** the schema is rejected at compile time

#### Scenario: Unwrapped element
- **WHEN** a frame contains `Bytes<size::Fixed<1>>` without a `Field` around it
- **THEN** the schema is rejected at compile time

#### Scenario: Message outside contents
- **WHEN** a frame contains a `Content` without `Contents` around it
- **THEN** the schema is rejected at compile time

### Requirement: Field naming
`Field<ID, Element>` SHALL give an element a local name. It MUST NOT add wire bytes or parsing behavior of its own.

#### Scenario: Named element has the wire size of the element
- **GIVEN** a frame whose only member is `Field<1, Bytes<size::Fixed<1>>>`
- **WHEN** the parser receives one byte
- **THEN** it consumes that byte and delivers the frame

### Requirement: Element kinds
The schema SHALL offer five element kinds: opaque `Bytes`, codec-decoded `Value`, preset `Enum`, heterogeneous `Tuple`, and repeated `List`. Every element MUST declare a size policy, and `Tuple` and `List` MUST also declare a split policy. There is no default policy.

#### Scenario: Bytes without a size policy
- **WHEN** a field uses `Bytes<>`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Framing field as an element
- **WHEN** a `Field` wraps a `Stop` marker
- **THEN** the declaration is rejected

### Requirement: Container composition
Containers SHALL nest to any depth. A `Tuple` MUST have at least one member, and its members MUST be `Field` descriptions. A `List` repeats one unwrapped element, so its repetitions have no IDs.

#### Scenario: Nested tuples
- **GIVEN** a tuple that holds a two-byte tuple followed by a one-byte value
- **WHEN** the parser receives `41 42 09`
- **THEN** the inner tuple holds `41 42` and the outer value is 9

#### Scenario: Tuple without members
- **WHEN** a tuple declares no members
- **THEN** the declaration is rejected at compile time

#### Scenario: [compile-check] Named list element
- **WHEN** a list repeats a `Field`
- **THEN** the declaration is rejected

### Requirement: Local field IDs
IDs SHALL be unique among the immediate `Field` members of one `Frame`, `Tuple`, or `Content`, whatever their element kinds. A `Content` MUST NOT reuse an ID of its `Frame`, because both are read through one scope. Other separate scopes, including two `Content`s, MAY reuse an ID, and IDs of different types never collide.

#### Scenario: Duplicate ID in a frame
- **WHEN** two members of one frame use the ID 1
- **THEN** the schema is rejected at compile time

#### Scenario: Duplicate ID in a tuple
- **WHEN** two members of one tuple use the ID 1
- **THEN** the schema is rejected at compile time

#### Scenario: Duplicate ID in a message
- **WHEN** two members of one `Content` use the ID 1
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
`List<Element, MinNum, MaxNum, ...>` SHALL use `MaxNum` as both its count limit and its storage capacity. `MaxNum` MUST be positive and `MinNum` MUST NOT exceed it. `MinNum == 0` permits an empty list.

#### Scenario: Zero capacity
- **WHEN** a list declares `MaxNum` as 0
- **THEN** the declaration is rejected at compile time

#### Scenario: Reversed limits
- **WHEN** a list declares `MinNum` as 2 and `MaxNum` as 1
- **THEN** the declaration is rejected at compile time

#### Scenario: Empty list
- **GIVEN** a list with `MinNum` 0 and a one-byte size prefix
- **WHEN** the parser receives a prefix of zero
- **THEN** the list has no elements

### Requirement: Caller-owned storage
Parsing SHALL NOT use the heap or copy payload bytes. Containers MUST own fixed storage for all their descendants.

#### Scenario: Bytes refer to the input
- **WHEN** a frame with `Bytes` fields of every size policy is parsed
- **THEN** each span points into the input, and the input is unchanged

#### Scenario: [compile-check] List storage
- **WHEN** a list has `MaxNum` 4
- **THEN** its storage is an array of four elements

### Requirement: Compile-time structure validation
An invalid schema SHALL be rejected at compile time, by its declarations or by `check::validate_structure`. The parser relies on that and MUST check only facts that arrive on the wire.

#### Scenario: Invalid nested element
- **GIVEN** a frame field that holds a tuple whose fixed slot cannot hold its member
- **WHEN** the frame structure is validated
- **THEN** compilation fails with a diagnostic that names the violated rule

#### Scenario: [compile-check] Valid composition
- **WHEN** the structure of a valid frame with nested containers is validated
- **THEN** compilation succeeds

### Requirement: Frame contents
`Contents<Content...>` SHALL list the messages that a frame can carry at one position; a received frame carries exactly one of them. It MUST list at least one `Content` and appear only directly in a `Frame`, at most once.

#### Scenario: Header and trailer around the message
- **GIVEN** a frame with `Start<2>`, a one-byte command, `Contents`, and `Stop<3>`, where command 1 selects two bytes of `Bytes`
- **WHEN** the parser receives `02 01 41 42 03`
- **THEN** the message holds `41 42`, and the frame occupies five bytes

#### Scenario: Two lists of messages
- **WHEN** a frame has two `Contents`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Empty list of messages
- **WHEN** a frame uses `Contents<>`
- **THEN** the declaration is rejected

#### Scenario: [compile-check] Contents as an element
- **WHEN** a `Field`, a `Tuple`, or a `List` holds `Contents`
- **THEN** the declaration is rejected

### Requirement: Message content
`Content<MatchPolicy, Fields...>` SHALL describe one message as a sequence of `Field` descriptions in wire order. It adds no wire bytes of its own and MAY have no fields. It MUST NOT hold framing fields. A frame MUST have at least one other member if any of its messages has no fields.

#### Scenario: Message without fields
- **GIVEN** a one-byte command, `Contents` with an empty message for command 1, and `Stop<3>`
- **WHEN** the parser receives `01 03`
- **THEN** it consumes both bytes and delivers the empty message

#### Scenario: Frame that could be empty
- **WHEN** a frame holds only `Contents`, and one of its messages has no fields
- **THEN** the schema is rejected at compile time, because the frame could occupy no bytes

#### Scenario: [compile-check] Framing field in a message
- **WHEN** a `Content` holds a `Length`
- **THEN** the declaration is rejected

### Requirement: Message storage
`Contents` SHALL own storage for one message at a time, large enough for any listed message, and MUST NOT use the heap.

#### Scenario: [compile-check] Shared storage
- **WHEN** `Contents` lists two messages, each with a list of 64 elements
- **THEN** it is smaller than the two messages together
