# Spec Delta

## MODIFIED Requirements

### Requirement: Cases and surrounding sequences
Under `size::to_region_end`, a case SHALL NOT contain a sequence that may end the `enumeration`. A case, also of a first member further in, MUST NOT make a position look omitted or ended: under `delimited` or in a list, it must not start with the separator, nor hold an end where that end is tested. Cases behind a prefix or an opening marker are free of this. Zero padding and sequences that start inside a case and end after it are not checked.

#### Scenario: Terminator of the container
- **WHEN** a tuple terminated by `\r\n` holds an `enumeration` with the case `OK\r\n` under `size::to_region_end`
- **THEN** the schema is rejected at compile time

#### Scenario: Separator of the container
- **WHEN** a comma-delimited tuple holds an `enumeration` with the case `A,B` under `size::to_region_end`
- **THEN** the schema is rejected at compile time

#### Scenario: Case that starts with the separator
- **WHEN** a comma-delimited tuple holds an `enumeration` with the case `,A` under `size::matched` or `size::fixed<2>`
- **THEN** the schema is rejected at compile time

#### Scenario: Case that starts with the end of a list
- **WHEN** a `to_region_end` list of `enumeration` elements with the case `\nA` under `size::matched` precedes `stop<'\n'>`
- **THEN** the schema is rejected at compile time

#### Scenario: Case of a first member
- **WHEN** an implicit list terminated by `\n` holds fixed tuples whose first member is an `enumeration` with the case `\nA` under `size::matched`
- **THEN** the schema is rejected at compile time

#### Scenario: Separator inside a matched case
- **GIVEN** a comma-delimited tuple of an `enumeration` with the cases `A` and `A,B` under `size::matched`, and a second member
- **WHEN** the content is `A,B,1` and then `A,1`
- **THEN** the field holds the second case and then the first

#### Scenario: Scanned stop
- **WHEN** an `enumeration` with the case `OK\r\n` under `size::to_region_end` precedes `stop<'\r', '\n'>`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Case before the scan starts
- **WHEN** an `enumeration` with the case `OK\r\n` under `size::matched` precedes a `to_region_end` field and `stop<'\r', '\n'>`
- **THEN** the schema is valid

#### Scenario: [compile-check] Stop at a known position
- **WHEN** a `length` bounds an `enumeration` with the case `OK\r\n` under `size::to_region_end` before `stop<'\r', '\n'>`
- **THEN** the schema is valid

#### Scenario: Separator inside an enclosure
- **GIVEN** a comma-delimited tuple that holds a quotable `enumeration` with the cases `A` and `A,B`
- **WHEN** the member is `"A,B"` and then `A`
- **THEN** the field holds the second case and then the first
