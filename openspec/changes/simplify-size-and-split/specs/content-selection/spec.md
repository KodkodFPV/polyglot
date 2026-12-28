# Spec Delta

## MODIFIED Requirements

### Requirement: Always policy
`match::always` SHALL hold for every frame. A `content` without a match policy MUST be rejected, so that a message never matches everything by omission.

#### Scenario: Unknown message is delivered
- **GIVEN** a `length` over `contents` that ends with a `match::always` content of `bytes<size::implicit>`
- **WHEN** the input holds a frame with an unlisted command followed by a frame with a listed one
- **THEN** the first call delivers the raw bytes and returns the size of its frame, and the next call delivers the listed message

#### Scenario: [compile-check] Missing policy
- **WHEN** a `content` starts with a `field`
- **THEN** the declaration is rejected
