# Spec Delta

## ADDED Requirements

### Requirement: Absent fields
An `optional` field SHALL be absent if its tuple ends before the position of the field. It then reads like an omitted position: its element is cleared recursively, and none of the element's own rules apply. An optional field whose position exists is parsed like any other, with the same errors.

#### Scenario: Fewer positions than fields
- **GIVEN** a tuple of a number, an optional text, and an optional number, separated by commas and terminated by a newline
- **WHEN** the content is `5,abc,7`, `5,abc`, or `5`
- **THEN** all fields have values, the last one is absent, or the last two are absent

#### Scenario: Omitted optional fields
- **GIVEN** the same tuple
- **WHEN** the content is `5,,7`, `5,abc,`, or `5,`
- **THEN** each empty position is omitted, and in `5,` the last field is absent

#### Scenario: Invalid optional field
- **GIVEN** the same tuple
- **WHEN** the content is `5,abc,x`
- **THEN** parsing returns `codec_invalid_character`

#### Scenario: Field of an earlier frame
- **GIVEN** a comma-delimited tuple of a number, and optional fields with a text, a list, and a tuple
- **WHEN** a frame fills all of them, and the next one has only the number
- **THEN** the text returns `field_omitted`, the list is empty, and the members of the inner tuple have no values

#### Scenario: Absent quoted field
- **GIVEN** a comma-delimited tuple of a number and an optional quoted text
- **WHEN** the content is `5`
- **THEN** the frame is valid, and the text is absent

#### Scenario: Every end of a tuple
- **GIVEN** comma-delimited tuples of a number and an optional number that end by a `stop`, a terminator, quotes, a size prefix, or a `length`
- **WHEN** the content is `5`
- **THEN** the second number is absent, and the whole frame is consumed

#### Scenario: End from a container further out
- **GIVEN** a list separated by `;` and terminated by a newline, whose elements are comma-delimited `size::implicit` tuples of a number and an optional number
- **WHEN** the decoder receives `5;6,7` and a newline
- **THEN** the second number is absent in the first tuple, and 7 in the second

#### Scenario: Input that arrives byte by byte
- **GIVEN** a comma-delimited tuple of a number and an optional number, terminated by `\r\n`
- **WHEN** `5`, `5\r`, and `5\r\n` have arrived
- **THEN** the first two calls return `frame_not_ready`, and the third delivers the frame

### Requirement: Tuple of optional fields
A tuple with only `optional` fields SHALL accept empty content, and all its fields are then absent.

#### Scenario: Empty content of a known end
- **GIVEN** comma-delimited tuples of two optional numbers, one with a terminator, one with quotes, and one with a one-byte size prefix
- **WHEN** the content is empty
- **THEN** the frames are valid, and both numbers are absent

#### Scenario: Only a separator between optional fields
- **GIVEN** the same tuples
- **WHEN** the content is `,`
- **THEN** both numbers are omitted

### Requirement: Absent fields before reserved fields
Where fields are reserved behind a tuple and a sequence ends the region, an `optional` field SHALL be absent if no separator follows the field before it. The first position is tested by "Empty positions before reserved fields". A tuple with only optional fields therefore has no positions if its first element takes no bytes, and an element that needs bytes returns its error.

#### Scenario: Absent field before a checksum
- **GIVEN** a frame of a `size::implicit` comma-delimited tuple of a text and an optional quotable text, a four-byte field, and `stop<';'>`
- **WHEN** the decoder receives `5,abc1234;`, `5,"x;y"1234;`, or `51234;`
- **THEN** the optional text is `abc`, `x;y`, or absent, and the last field holds `1234`

#### Scenario: No positions before a checksum
- **GIVEN** the same frame, whose texts are both optional and `size::implicit`
- **WHEN** the decoder receives `1234;`
- **THEN** both texts are absent, and the last field holds `1234`

#### Scenario: First optional field that needs no bytes
- **GIVEN** the same frame, whose first field is an optional `enumeration` with the cases `A` and empty under `size::matched`
- **WHEN** the decoder receives `1234;`
- **THEN** the `enumeration` is absent, and does not hold the empty case

#### Scenario: First optional field that requires quotes
- **GIVEN** the same frame, whose texts are both optional and quoted
- **WHEN** the decoder receives `1234;`
- **THEN** parsing returns `field_invalid_quote`

#### Scenario: Separator before an optional field that requires quotes
- **GIVEN** the same frame with a `size::implicit` text and an optional quoted text
- **WHEN** the decoder receives `,1234;`
- **THEN** parsing returns `field_invalid_quote`

## MODIFIED Requirements

### Requirement: Position count
A tuple SHALL have a position for each field without the marker `optional`, and at most one for each of its fields. Fields without the marker are not filled in when they are missing. A list SHALL satisfy `MinNum <= count <= MaxNum`, including omitted positions. A violation returns `container_invalid_count`.

#### Scenario: Missing tuple member
- **GIVEN** a comma-delimited tuple with three members
- **WHEN** the content is `12,34` or `12,34,56,78`
- **THEN** parsing returns `container_invalid_count`

#### Scenario: Limits of a tuple with optional fields
- **GIVEN** a comma-delimited tuple of two numbers and an optional number
- **WHEN** the content is empty, `1`, or `1,2,3,4`
- **THEN** parsing returns `container_invalid_count`

#### Scenario: List below its minimum
- **GIVEN** a list with `MinNum` 2
- **WHEN** its content holds one record
- **THEN** parsing returns `container_invalid_count`

#### Scenario: List above its maximum
- **GIVEN** a comma-delimited list with `MaxNum` 4
- **WHEN** the content is `a,b,c,d,e`
- **THEN** parsing returns `container_invalid_count`
