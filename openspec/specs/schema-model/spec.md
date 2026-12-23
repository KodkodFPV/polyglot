# schema-model Specification

## Purpose

Defines how a frame is described at compile time: its fields, elements, local names, and composition, and when a description is rejected.

## Requirements

### Requirement: Frame field order
`Frame<Fields...>` SHALL describe its top-level fields in wire order. It MUST contain at least one member, and every member MUST be a `Field<ID, Element>` or a framing field: `Start`, `Stop`, `Delimiter`, `Length`, or `Checksum`.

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
IDs SHALL be unique among the immediate `Field` members of one `Frame` or `Tuple`, whatever their element kinds. Separate scopes MAY reuse an ID, and IDs of different types never collide.

#### Scenario: Duplicate ID in a frame
- **WHEN** two members of one frame use the ID 1
- **THEN** the schema is rejected at compile time

#### Scenario: Duplicate ID in a tuple
- **WHEN** two members of one tuple use the ID 1
- **THEN** the schema is rejected at compile time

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
