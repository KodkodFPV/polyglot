# Spec Delta

## MODIFIED Requirements

### Requirement: Validated delivery
A successful call SHALL invoke the callback exactly once, after all length and checksum checks. On an error the callback MUST NOT run.

#### Scenario: Valid frame
- **WHEN** a complete, valid frame is parsed
- **THEN** the callback runs once

#### Scenario: Wrong length or checksum
- **WHEN** the length or the checksum of an otherwise valid frame is wrong
- **THEN** the call returns `field_invalid_length` or `checksum_invalid`, and the callback does not run

### Requirement: Parser construction
`parser(frame, callback)` SHALL store both by value. It can be neither copied nor moved. The callback MUST accept `const frame_data<Frame>&`; its return value is ignored. For a frame with `contents`, the callback MUST instead accept `const frame_data<Frame, Content>&` for every listed `content`.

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

### Requirement: Reparsing from the first byte
Each call SHALL parse the frame from its first byte, and nothing is kept between calls. After `frame_not_ready`, the application calls `process()` again with the frame from its first byte and any new bytes appended. The buffer MAY move between calls.

#### Scenario: Every split of a frame
- **WHEN** any proper prefix of a frame is parsed, once or repeatedly, and then the whole frame
- **THEN** each prefix returns `frame_not_ready`, and the last call delivers the frame once

#### Scenario: Moved buffer
- **GIVEN** a call that returned `frame_not_ready`
- **WHEN** the complete frame arrives in another buffer and the first one is overwritten
- **THEN** the call succeeds, and all spans refer to the new buffer

### Requirement: Incomplete input
`frame_not_ready` SHALL mean that the frame needs more input. A size that contradicts its region is reported immediately, while a missing terminator is reported once its whole region has arrived.

#### Scenario: Contradicting size
- **GIVEN** a `length` of 2 over a field with a one-byte prefix
- **WHEN** the prefix states five bytes and nothing else has arrived
- **THEN** parsing returns `field_invalid_length`

#### Scenario: Missing terminator in a bounded region
- **GIVEN** a `length` of 3 over a field terminated by `\r\n`
- **WHEN** `A`, `AB`, and then `ABC` have arrived
- **THEN** the first two calls return `frame_not_ready`, and the third returns `field_invalid_terminator`

#### Scenario: Missing scanned marker
- **GIVEN** a field that ends at a scanned `stop`
- **WHEN** no stop has arrived
- **THEN** parsing returns `frame_not_ready`

### Requirement: Complete container content
A container SHALL be split only after its whole content has arrived. Its elements never wait for input, and their errors appear only then.

#### Scenario: Error in a partial container
- **GIVEN** a prefixed list of enum elements whose only case is `A`
- **WHEN** the prefix states two bytes and only the invalid byte `X` has arrived
- **THEN** parsing returns `frame_not_ready`, and `field_invalid_enum` after the second byte

### Requirement: Error causes
An error SHALL name the rule that the input violates. Framing errors are distinct from codec errors, and an error of a `value` codec is returned unchanged.

#### Scenario: Unusable size or contradicted extent
- **WHEN** a decoded size prefix is unusable, or a field contradicts the declared or scanned frame extent
- **THEN** parsing returns `field_invalid_length`

#### Scenario: Region not filled or exceeded
- **WHEN** a field cannot fit its region, a present child leaves slot bytes unused, or a container misses its content
- **THEN** parsing returns `field_invalid_size`

#### Scenario: Enclosure errors
- **WHEN** an opened enclosure cannot close before a known end, or its closing marker meets neither a separator nor the container end
- **THEN** parsing returns `field_invalid_quote` or `field_invalid_separator`

#### Scenario: Codec error
- **GIVEN** a `value` whose codec rejects `FF` with `codec_invalid_character`
- **WHEN** the value byte is `FF`
- **THEN** parsing returns `codec_invalid_character`
