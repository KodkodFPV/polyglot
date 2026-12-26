# Spec Delta

## ADDED Requirements

### Requirement: Codec without state
A codec MUST be default constructible and MUST NOT have state: whatever it can be set to is a part of its type. This applies to the codecs of a `value`, a `length`, a `checksum`, and a size prefix.

#### Scenario: [compile-check] Codec with state
- **GIVEN** a codec with a data member that holds an offset
- **WHEN** a `value`, a `length`, a `checksum`, or a size prefix uses it
- **THEN** the declaration is rejected

#### Scenario: Setting in the type
- **GIVEN** a one-byte codec that adds the offset in its template parameter, and a frame that holds a value with the offset 10 and a message with a list of values with the offset 20
- **WHEN** the value byte is `01` and the list is `01 02`
- **THEN** the value is 11, and the list holds 21 and 22
