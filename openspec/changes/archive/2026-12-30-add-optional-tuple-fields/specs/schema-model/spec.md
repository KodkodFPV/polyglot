# Spec Delta

## ADDED Requirements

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

## MODIFIED Requirements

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
