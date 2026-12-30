# Spec Delta

## RENAMED Requirements

- FROM: `### Requirement: Parser construction`
- TO: `### Requirement: Decoder construction`

## MODIFIED Requirements

### Requirement: Decoder construction
`decoder(frame, callback)` SHALL take the schema from the type of `frame`, which holds no data, and store the callback by value. The decoder can be neither copied nor moved. The callback MUST accept `const frame_data<Frame>&`; its return value is ignored. For a frame with `contents`, the callback MUST instead accept `const frame_data<Frame, Content>&` for every listed `content`.

#### Scenario: [compile-check] Copy and move
- **WHEN** the decoder type is examined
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

### Requirement: Callback restrictions
The callback SHALL NOT call `process()` on the same decoder: a nested call overwrites the delivered data and the consumed count. Callback exceptions propagate to the caller, so that call returns no consumed count. References captured by the callback MUST remain valid while the decoder is in use.

#### Scenario: Throwing callback
- **WHEN** the callback throws and the next call receives a valid frame
- **THEN** the exception reaches the caller, and the next call succeeds
