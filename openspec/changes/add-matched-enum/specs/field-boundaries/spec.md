# Spec Delta

## ADDED Requirements

### Requirement: Matched size
`size::Matched` SHALL end a field after the `Enum` case that matches, without a prefix or terminator of its own. Only `Enum` accepts it. Its width MUST NOT count as known, even if all cases have the same length.

#### Scenario: Matched field inside a length
- **GIVEN** a `Length` over an `Enum` with the cases `A` and `BCD` under `size::Matched` and a `ToRegionEnd` field
- **WHEN** the parser receives `05 42 43 44 31 32`
- **THEN** the `Enum` holds the case `BCD`, and the second field holds `31 32`

#### Scenario: Matched field that leaves slot bytes
- **GIVEN** a comma-delimited tuple with a newline terminator that holds an `Enum` with the case `OK` under `size::Matched` and a second member
- **WHEN** the parser receives `OK1,2\n`
- **THEN** parsing returns `FieldInvalidSize`

#### Scenario: Matched field after an open-ended one
- **WHEN** a `ToRegionEnd` field precedes an `Enum` with the cases `A` and `B` under `size::Matched` and a `Stop`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Other elements
- **WHEN** `Bytes`, a `Value`, a `Tuple`, or a `List` uses `size::Matched`
- **THEN** the declaration is rejected
