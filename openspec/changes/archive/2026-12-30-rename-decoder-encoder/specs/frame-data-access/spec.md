# Spec Delta

## MODIFIED Requirements

### Requirement: Lifetime of frame data
`frame_data` SHALL be a view, not a snapshot. The next `process()` call overwrites decoded values, and byte spans are valid only while the input bytes they refer to are. The application MUST copy whatever outlives the callback. For a frame with `contents`, the view itself MUST NOT be used after the next `process()` call, which may store another message.

#### Scenario: Data refers to parser storage
- **WHEN** a stored value changes after the view was created
- **THEN** the view and its copies show the new value

#### Scenario: Spans refer to the input
- **WHEN** a `bytes` field is read
- **THEN** its span points to the bytes in the application's input

#### Scenario: Omitted leaf after a present one
- **GIVEN** a message whose tuple held a value in its second member
- **WHEN** the next frame carries the same message and omits that member
- **THEN** the member has no value
