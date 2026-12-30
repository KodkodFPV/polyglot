# Spec Delta

## MODIFIED Requirements

### Requirement: Known widths and omission
Known-width checks SHALL take omitted positions and absent fields into account. They compare the smallest and the largest possible content, so a width between them that no combination of elements produces is not detected.

#### Scenario: [compile-check] Omitted members
- **WHEN** a one-byte comma-delimited tuple has two `bytes<size::fixed<8>>` members
- **THEN** the schema is valid, because a single comma omits both members

#### Scenario: [compile-check] Absent members
- **WHEN** a one-byte tuple separated by `->` has a one-byte field and two optional fields
- **THEN** the schema is valid, because the first field alone fills the tuple

#### Scenario: Content below the minimum
- **WHEN** a one-byte tuple separated by `->` has a two-byte field and an optional field
- **THEN** the schema is rejected at compile time, because the content has at least the first field or a separator

#### Scenario: Content beyond the maximum
- **WHEN** a five-byte comma-delimited tuple has two one-byte members
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Unreachable width inside the range
- **WHEN** a three-byte comma-delimited tuple has two `bytes<size::fixed<4>>` members
- **THEN** the schema is accepted, although only one, five, and nine bytes can occur

#### Scenario: [compile-check] Width between the limits
- **WHEN** a three-byte implicit list has one or two elements of two bytes
- **THEN** the schema is valid, although every frame returns `field_invalid_size`
