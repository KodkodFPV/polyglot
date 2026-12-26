# Spec Delta

## MODIFIED Requirements

### Requirement: Cases and surrounding sequences
Under `size::to_region_end`, the declared bytes of a case SHALL NOT contain a sequence that may end the `enumeration`. Under `fixed`, `terminated`, and `matched`, the case of an `enumeration` that is itself a position of a `delimited` container or of a list MUST NOT start with the separator or terminator of that container, because the position would be read as omitted or as the end. Other policies, zero padding, and sequences that start inside a case and end after it are not checked.

#### Scenario: Terminator of the container
- **WHEN** a tuple terminated by `\r\n` holds an `enumeration` with the case `OK\r\n` under `size::to_region_end`
- **THEN** the schema is rejected at compile time

#### Scenario: Separator of the container
- **WHEN** a comma-delimited tuple holds an `enumeration` with the case `A,B` under `size::to_region_end`
- **THEN** the schema is rejected at compile time

#### Scenario: Case that starts with the separator
- **WHEN** a comma-delimited tuple holds an `enumeration` with the case `,A` under `size::matched` or `size::fixed<2>`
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
