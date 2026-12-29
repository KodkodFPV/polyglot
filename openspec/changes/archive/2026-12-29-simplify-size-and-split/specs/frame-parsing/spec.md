# Spec Delta

## MODIFIED Requirements

### Requirement: Complete container content
A container whose end is found before its elements are parsed SHALL be split only after its whole content has arrived. That is a `fixed` or `dynamic` container, an open one without an enclosure that a `length` bounds, and a list that is cut out before reserved fields. The elements of any other container are parsed as they arrive: they return `frame_not_ready` while more input could change the result, and their errors appear at once.

#### Scenario: Error in a partial container
- **GIVEN** a prefixed list of enum elements whose only case is `A`
- **WHEN** the prefix states two bytes and only the invalid byte `X` has arrived
- **THEN** parsing returns `frame_not_ready`, and `field_invalid_enum` after the second byte

#### Scenario: Error before the terminator
- **GIVEN** a list of the same one-byte enum elements terminated by a newline
- **WHEN** only the invalid byte `X` has arrived
- **THEN** parsing returns `field_invalid_enum`

#### Scenario: Separator that may become an end
- **GIVEN** a list of `bytes` separated by `\r` and terminated by `\r\n`
- **WHEN** `a\r` has arrived, and then `\n`
- **THEN** the first call returns `frame_not_ready`, and the second delivers one element that holds `a`

#### Scenario: Error in a partial enclosure
- **GIVEN** an implicit list in brackets of enum elements whose only case is `A`
- **WHEN** only `[X` has arrived
- **THEN** parsing returns `field_invalid_enum`

### Requirement: Error causes
An error SHALL name the rule that the input violates. Framing errors are distinct from codec errors, and an error of a `value` codec is returned unchanged.

#### Scenario: Unusable size or contradicted extent
- **WHEN** a decoded size prefix is unusable, or a field contradicts the declared or scanned frame extent
- **THEN** parsing returns `field_invalid_length`

#### Scenario: Region not filled or exceeded
- **WHEN** a field cannot fit its region, or the elements of a container do not use all of its known content
- **THEN** parsing returns `field_invalid_size`

#### Scenario: Enclosure errors
- **WHEN** a required opening marker is missing, or an enclosure cannot close before a known end
- **THEN** parsing returns `field_invalid_quote`

#### Scenario: Bytes behind an enclosure
- **WHEN** other bytes follow a closing marker than the ones that must stand there
- **THEN** parsing returns the error of that place: `field_invalid_separator` before a separator, `field_invalid_size` in a known content, and `field_invalid_stop` before a stop

#### Scenario: Codec error
- **GIVEN** a `value` whose codec rejects `FF` with `codec_invalid_character`
- **WHEN** the value byte is `FF`
- **THEN** parsing returns `codec_invalid_character`
