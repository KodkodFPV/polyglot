# enum-matching Specification

## Purpose

Defines how an `Enum` element maps a finite set of preset byte sequences to typed values, without a codec.

## Requirements

### Requirement: Enum cases
`Enum<T, SizePolicy, Cases...>` SHALL match value bytes against its preset cases. Each case has a byte sequence and a value of exactly type `T`, which need not be a C++ enum. At least one case is required.

#### Scenario: Matching case
- **GIVEN** an `Enum` with the cases `A` for 1 and `OK` for 2 under `size::Fixed<4>`
- **WHEN** the field bytes are `4F 4B 00 00`
- **THEN** the field holds the value 2

#### Scenario: No matching case
- **GIVEN** the same field
- **WHEN** the field bytes are `58 00 00 00`
- **THEN** parsing returns `FieldInvalidEnum`

#### Scenario: [compile-check] Case value of another type
- **WHEN** an `Enum` of `int` declares a case with an unsigned value
- **THEN** the declaration is rejected

#### Scenario: [compile-check] No cases
- **WHEN** an `Enum` declares no cases
- **THEN** the declaration is rejected

### Requirement: Boundary before matching
The size policy SHALL resolve the value bytes first. Matching MUST NOT change a field's boundary.

#### Scenario: Incomplete field
- **GIVEN** an `Enum` with the case `OK` under `size::Fixed<4>`
- **WHEN** only `4F 4B` has arrived
- **THEN** parsing returns `FrameNotReady`

### Requirement: Fixed-width padding
Under `size::Fixed<N>`, a case SHALL match its byte sequence followed by zero bytes through width `N`.

#### Scenario: Nonzero padding
- **GIVEN** an `Enum` with the case `OK` under `size::Fixed<4>`
- **WHEN** the field bytes are `4F 4B 00 01` or `4F 4B 20 20`
- **THEN** parsing returns `FieldInvalidEnum`

### Requirement: Exact match under other policies
Under every other size policy, the complete value bytes SHALL equal the case, including any zero bytes.

#### Scenario: Trailing zero is significant
- **GIVEN** the cases `41` for 1 and `41 00` for 2 under a dynamic, terminated, or `ToRegionEnd` size
- **WHEN** the value bytes are `41 00`
- **THEN** the field holds the value 2

#### Scenario: Additional zero
- **GIVEN** the same field
- **WHEN** the value bytes are `41 00 00`
- **THEN** parsing returns `FieldInvalidEnum`

### Requirement: Empty case
A case SHALL be allowed to have an empty byte sequence.

#### Scenario: Empty value bytes
- **GIVEN** an `Enum` whose only case is empty, under any size policy
- **WHEN** the value bytes are empty, or all zero under `size::Fixed`
- **THEN** the field holds the value of that case

### Requirement: Distinct cases
Case values SHALL be unique, and so SHALL their wire representations. Cases that become identical after fixed-width padding are duplicates. A sequence MUST fit a fixed width.

#### Scenario: Repeated value
- **WHEN** two cases have the same value
- **THEN** the declaration is rejected at compile time

#### Scenario: Repeated sequence
- **WHEN** two cases have the same byte sequence
- **THEN** the declaration is rejected at compile time

#### Scenario: Same representation after padding
- **WHEN** the cases `41` and `41 00 00` are declared under `size::Fixed<4>`
- **THEN** the declaration is rejected at compile time

#### Scenario: Case wider than the field
- **WHEN** a three-byte case is declared under `size::Fixed<2>`
- **THEN** the declaration is rejected at compile time

### Requirement: Cases and terminators
Under `size::Terminated`, a case SHALL NOT complete the terminator early, alone or together with the terminator that follows it.

#### Scenario: Terminator inside a case
- **WHEN** the case `A;B` is declared under `size::Terminated<';'>`
- **THEN** the declaration is rejected at compile time

#### Scenario: Terminator across the join
- **WHEN** the case `AB` is declared under a terminator `ABA`
- **THEN** the declaration is rejected at compile time
