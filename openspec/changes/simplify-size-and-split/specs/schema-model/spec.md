# Spec Delta

## MODIFIED Requirements

### Requirement: Compile-time structure validation
An invalid schema SHALL be rejected at compile time, by its declarations or by `check::validate_structure`. The parser relies on that and MUST check only facts that arrive on the wire.

#### Scenario: Invalid nested element
- **GIVEN** a frame field that holds a three-byte tuple of two one-byte members
- **WHEN** the frame structure is validated
- **THEN** compilation fails with a diagnostic that names the violated rule

#### Scenario: [compile-check] Valid composition
- **WHEN** the structure of a valid frame with nested containers is validated
- **THEN** compilation succeeds
