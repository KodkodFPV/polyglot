# Spec Delta

## MODIFIED Requirements

### Requirement: Parser construction
`Parser(frame, callback)` SHALL store both by value. It can be neither copied nor moved. The callback MUST accept `const FrameData<Frame>&`; its return value is ignored. For a frame with `Contents`, the callback MUST instead accept `const FrameData<Frame, Content>&` for every listed `Content`.

#### Scenario: [compile-check] Copy and move
- **WHEN** the parser type is examined
- **THEN** it is neither copyable nor movable

#### Scenario: Unsuitable callback
- **WHEN** the callback accepts an `int` instead of the frame data
- **THEN** compilation fails

#### Scenario: Callback with a result
- **WHEN** the callback returns 42
- **THEN** the call still returns the consumed byte count

#### Scenario: Overload per message
- **GIVEN** a callback with one overload for each of two messages
- **WHEN** a frame with the second message is parsed
- **THEN** only the overload for the second message runs, once

#### Scenario: Message without an overload
- **WHEN** the callback does not accept one of the listed messages
- **THEN** compilation fails
