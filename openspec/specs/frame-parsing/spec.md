# frame-parsing Specification

## Purpose

Defines the decoder call: what it consumes and reports, how it treats partial input, when it invokes the callback, and what the application must take care of.

## Requirements

### Requirement: One frame per call
`process()` SHALL parse one frame from the start of a view of application-owned input and return the consumed byte count or an error. The application owns the buffer, the transport, and recovery after an error.

#### Scenario: Concatenated frames
- **GIVEN** input that holds a six-byte frame followed by a five-byte frame
- **WHEN** `process()` is called with the input and then with the remaining bytes
- **THEN** the calls return 6 and 5, and each delivers one frame

#### Scenario: Valid frame after an error
- **WHEN** a call returns an error and the next call receives a valid frame
- **THEN** the next call succeeds

### Requirement: Validated delivery
A successful call SHALL invoke the callback exactly once, after all length and checksum checks. On an error the callback MUST NOT run.

#### Scenario: Valid frame
- **WHEN** a complete, valid frame is parsed
- **THEN** the callback runs once

#### Scenario: Wrong length or checksum
- **WHEN** the length or the checksum of an otherwise valid frame is wrong
- **THEN** the call returns `field::invalid_length` or `field::invalid_checksum`, and the callback does not run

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

### Requirement: Reparsing from the first byte
Each call SHALL parse the frame from its first byte, and nothing is kept between calls. After `decoder::frame_not_ready`, the application calls `process()` again with the frame from its first byte and any new bytes appended. The buffer MAY move between calls.

#### Scenario: Every split of a frame
- **WHEN** any proper prefix of a frame is parsed, once or repeatedly, and then the whole frame
- **THEN** each prefix returns `decoder::frame_not_ready`, and the last call delivers the frame once

#### Scenario: Moved buffer
- **GIVEN** a call that returned `decoder::frame_not_ready`
- **WHEN** the complete frame arrives in another buffer and the first one is overwritten
- **THEN** the call succeeds, and all spans refer to the new buffer

### Requirement: Incomplete input
`decoder::frame_not_ready` SHALL mean that the frame needs more input. A size that contradicts its region is reported immediately, while a missing terminator is reported once its whole region has arrived.

#### Scenario: Contradicting size
- **GIVEN** a `length` of 2 over a field with a one-byte prefix
- **WHEN** the prefix states five bytes and nothing else has arrived
- **THEN** parsing returns `field::invalid_length`

#### Scenario: Missing terminator in a bounded region
- **GIVEN** a `length` of 3 over a field terminated by `\r\n`
- **WHEN** `A`, `AB`, and then `ABC` have arrived
- **THEN** the first two calls return `decoder::frame_not_ready`, and the third returns `decoder::invalid_terminator`

#### Scenario: Missing scanned marker
- **GIVEN** a field that ends at a scanned `stop`
- **WHEN** no stop has arrived
- **THEN** parsing returns `decoder::frame_not_ready`

### Requirement: Complete container content
A container whose end is found before its elements are parsed SHALL be split only after its whole content has arrived. That is a `fixed` or `dynamic` container, an open one without an enclosure that a `length` bounds, and a list that is cut out before reserved fields. The elements of any other container are parsed as they arrive: they return `decoder::frame_not_ready` while more input could change the result, and their errors appear at once.

#### Scenario: Error in a partial container
- **GIVEN** a prefixed list of enum elements whose only case is `A`
- **WHEN** the prefix states two bytes and only the invalid byte `X` has arrived
- **THEN** parsing returns `decoder::frame_not_ready`, and `field::invalid_enum` after the second byte

#### Scenario: Error before the terminator
- **GIVEN** a list of the same one-byte enum elements terminated by a newline
- **WHEN** only the invalid byte `X` has arrived
- **THEN** parsing returns `field::invalid_enum`

#### Scenario: Separator that may become an end
- **GIVEN** a list of `bytes` separated by `\r` and terminated by `\r\n`
- **WHEN** `a\r` has arrived, and then `\n`
- **THEN** the first call returns `decoder::frame_not_ready`, and the second delivers one element that holds `a`

#### Scenario: Error in a partial enclosure
- **GIVEN** an implicit list in brackets of enum elements whose only case is `A`
- **WHEN** only `[X` has arrived
- **THEN** parsing returns `field::invalid_enum`

### Requirement: Error causes
An error SHALL name the rule that the input violates. Framing errors are distinct from codec errors, and an error of a `value` codec is returned unchanged.

#### Scenario: Unusable size or contradicted extent
- **WHEN** a decoded size prefix is too large for `std::size_t`, or a field contradicts the declared or scanned frame extent
- **THEN** parsing returns `field::invalid_length`

#### Scenario: Region not filled or exceeded
- **WHEN** a field cannot fit its region, or the elements of a container do not use all of its known content
- **THEN** parsing returns `decoder::invalid_size`

#### Scenario: Enclosure errors
- **WHEN** a required opening marker is missing, or an enclosure cannot close before a known end
- **THEN** parsing returns `decoder::invalid_quote`

#### Scenario: Bytes behind an enclosure
- **WHEN** other bytes follow a closing marker than the ones that must stand there
- **THEN** parsing returns the error of that place: `decoder::invalid_separator` before a separator, `decoder::invalid_size` in a known content, and `field::invalid_stop` before a stop

#### Scenario: Codec error
- **GIVEN** a `value` whose codec rejects `FF` with `codec::invalid_character`
- **WHEN** the value byte is `FF`
- **THEN** parsing returns `codec::invalid_character`

### Requirement: Callback restrictions
The callback SHALL NOT call `process()` on the same decoder: a nested call overwrites the delivered data and the consumed count. Callback exceptions propagate to the caller, so that call returns no consumed count. References captured by the callback MUST remain valid while the decoder is in use.

#### Scenario: Throwing callback
- **WHEN** the callback throws and the next call receives a valid frame
- **THEN** the exception reaches the caller, and the next call succeeds
