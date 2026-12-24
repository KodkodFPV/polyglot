# Spec Delta

## MODIFIED Requirements

### Requirement: Framing ranges
`From` and `To` SHALL be inclusive, zero-based positions of top-level frame fields, not IDs. Both MUST lie inside the frame, and `From` MUST NOT follow `To`. A container is one position, and a range covers its complete wire representation, including prefixes and terminators. `Contents` is also one position, and a range covers all fields of the message it carries.

#### Scenario: Position outside the frame
- **WHEN** `From` or `To` of a `Length` or `Checksum` names a position that does not exist
- **THEN** the schema is rejected at compile time

#### Scenario: Reversed range
- **WHEN** `From` is greater than `To`
- **THEN** the declaration is rejected at compile time

#### Scenario: Physical bytes in a range
- **GIVEN** a `Length` over a prefixed field and a comma-terminated field
- **WHEN** the parser receives `05 02 41 42 43 2C`
- **THEN** the length is valid, because it counts the prefix and the terminator

#### Scenario: Value bytes only
- **GIVEN** the same frame
- **WHEN** the length states only the three value bytes
- **THEN** parsing returns `FieldInvalidLength`

#### Scenario: Messages with different field counts
- **GIVEN** a one-byte `Length` over `Contents`, a one-byte command outside that range, `Contents`, and an 8-bit sum over all three, where command 1 selects one one-byte field and command 2 selects three
- **WHEN** the parser receives `01 01 05 07` and then `03 02 05 06 07 17`
- **THEN** both frames are valid
