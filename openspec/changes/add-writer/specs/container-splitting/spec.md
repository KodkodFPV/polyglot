# Spec Delta

## MODIFIED Requirements

### Requirement: Fixed split
`split::fixed<N>` SHALL assign exactly `N` wire bytes to each position, including a child's own prefix or terminator. A tuple with `K` members requires `K * N` content bytes, and a list requires a multiple of `N`. `N` MUST be positive.

#### Scenario: Prefix inside a slot
- **GIVEN** a tuple with two-byte slots whose second member has a one-byte prefix
- **WHEN** the content is `41 42 01 43`
- **THEN** the second member holds `43`

#### Scenario: Incomplete slot
- **GIVEN** a list with two-byte slots
- **WHEN** the content has three bytes
- **THEN** parsing returns `field_invalid_size`

#### Scenario: [compile-check] Child policies that can fill a slot
- **WHEN** an eight-byte slot holds `bytes` with `fixed<8>`, `dynamic<1, u8>`, or `terminated<0>`
- **THEN** the schema is valid
