# Spec Delta

## MODIFIED Requirements

### Requirement: Selection by header
Once the fields before `contents` are parsed, the decoder SHALL select the first `content`, in the order of `contents`, whose match policy holds. Selection reads only those fields, never the bytes of `contents`.

#### Scenario: Key selects the message
- **GIVEN** a one-byte command, where 1 selects two one-byte values and 2 selects one two-byte little-endian value
- **WHEN** the decoder receives `01 05 06` and then `02 05 06`
- **THEN** the first frame delivers the values 5 and 6, and the second delivers 1541

#### Scenario: First match wins
- **GIVEN** a `content` for class 1 and ID 7, followed by a `content` for class 1
- **WHEN** frames with the class and ID `01 07` and `01 03` are parsed
- **THEN** the first frame selects the first `content`, and the second frame selects the second

#### Scenario: Every split of a frame
- **GIVEN** a frame with a length, a command, `contents`, and a stop
- **WHEN** any proper prefix of a frame is parsed, and then the whole frame
- **THEN** each prefix returns `decoder::frame_not_ready`, and the last call delivers the selected message once

### Requirement: No fallback
The decoder SHALL parse only the selected `content`. If its fields are invalid, the call returns their error and MUST NOT try another `content`.

#### Scenario: Invalid selected message
- **GIVEN** a `content` for command 1 that holds an enum whose only case is `A`, followed by a `match::always` content with one byte
- **WHEN** the decoder receives `01 58`
- **THEN** parsing returns `field::invalid_enum`, and the callback does not run

### Requirement: Unknown message
When no `content` matches, parsing SHALL return `decoder::unknown_content` as soon as the fields before `contents` are parsed. The callback MUST NOT run, and later fields, including a checksum, are not examined.

#### Scenario: Unlisted key
- **GIVEN** a one-byte command, `contents` for commands 1 and 2 only, and a checksum
- **WHEN** only the command byte `09` has arrived
- **THEN** parsing returns `decoder::unknown_content`

#### Scenario: Unlisted enum key
- **GIVEN** an `enumeration` command and a `match::always` content
- **WHEN** the command bytes match no case
- **THEN** parsing returns `field::invalid_enum`, because the header is invalid before selection
