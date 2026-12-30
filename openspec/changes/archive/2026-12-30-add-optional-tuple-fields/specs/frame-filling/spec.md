# Spec Delta

## ADDED Requirements

### Requirement: Omitted optional fields
An `optional` field that is omitted SHALL get neither a position nor a separator if every field behind it is omitted as well. An omitted field before one that is given keeps its position, and so does a field without the marker. A field with a value counts as given, even if the value takes no bytes. Every field MUST still be given to `set`, with `std::nullopt` or an empty `std::optional` for an omitted one.

#### Scenario: Omitted fields at the end
- **GIVEN** a tuple of a number, an optional text, and an optional number, separated by commas and terminated by a newline
- **WHEN** 5, `abc`, and 7 are given, then `std::nullopt` for the last field, and then for the last two
- **THEN** the frames are `5,abc,7\n`, `5,abc\n`, and `5\n`

#### Scenario: Omitted field before a given one
- **GIVEN** the same tuple
- **WHEN** 5, an empty `std::optional`, and 7 are given
- **THEN** the frame is `5,,7\n`

#### Scenario: Omitted field without the marker
- **GIVEN** a comma-delimited tuple of two numbers and an optional number, terminated by a newline
- **WHEN** only the first number has a value
- **THEN** the frame is `5,\n`

#### Scenario: All fields omitted
- **GIVEN** a comma-delimited tuple of two optional numbers, terminated by a newline
- **WHEN** both are omitted
- **THEN** the frame is a newline, and the decoder reads both as absent

#### Scenario: Optional containers and quotes
- **GIVEN** a comma-delimited tuple of a number, an optional quoted text, and an optional list in brackets separated by `|`, terminated by a newline
- **WHEN** 5, `a,b` in double quotes, and the list 1 and 6 are given, and then only 5
- **THEN** the frames are `5,"a,b",[1|6]\n` and `5\n`

#### Scenario: Same values in both directions
- **GIVEN** a frame of `start`, a `length`, a comma-delimited tuple with two optional fields, a checksum, and `stop`
- **WHEN** it is written with every combination of given and omitted optional fields, and the decoder gets each result
- **THEN** the decoder consumes each frame and delivers the same values and omissions

#### Scenario: Optional field that is not given
- **WHEN** the callback gives a tuple without `set` for one of its optional fields
- **THEN** compilation fails with a diagnostic that every field must be set exactly once

### Requirement: Tuple without bytes
If a tuple has one field without the marker `optional` and at least one with it, and its fields and separators take no bytes, the encoder SHALL write one separator. Empty content has no positions, so the decoder would miss the first field.

#### Scenario: First field omitted
- **GIVEN** a comma-delimited tuple of a number and two optional numbers, terminated by a newline
- **WHEN** all three are omitted
- **THEN** the frame is `,\n`, and the decoder reads all three as omitted

#### Scenario: First field with an empty text
- **GIVEN** a comma-delimited tuple of a `size::implicit` text and an optional number, terminated by a newline
- **WHEN** an empty text is given, and the number is omitted
- **THEN** the frame is `,\n`, which the decoder reads as an omitted text

## MODIFIED Requirements

### Requirement: Omitted values
Under `split::delimited`, `std::nullopt` or an empty `std::optional` SHALL omit a member or an element, whatever its kind. Its position holds no bytes, also no markers, but it counts, except where "Omitted optional fields" leaves it out. A `std::optional` with a value gives that value. If the only position of a container is omitted, `process()` returns `container_invalid_count`, because empty content has no positions. Anywhere else, neither of them MUST compile.

#### Scenario: Omitted member
- **GIVEN** a comma-delimited tuple of three numbers
- **WHEN** 12, `std::nullopt`, and 34 are given
- **THEN** the content is `12,,34`

#### Scenario: Optional value
- **GIVEN** the same tuple
- **WHEN** the second value is a `std::optional` that holds 5, and then an empty one
- **THEN** the contents are `12,5,34` and `12,,34`

#### Scenario: Omitted element
- **WHEN** a comma-delimited list gets 1, `std::nullopt`, and 3
- **THEN** the content is `1,,3`

#### Scenario: Omitted container
- **GIVEN** a comma-delimited tuple whose second member is a list in brackets
- **WHEN** 1, `std::nullopt`, and 2 are given
- **THEN** the content is `1,,2`

#### Scenario: Only position omitted
- **GIVEN** a comma-delimited tuple with one member, and a comma-delimited list with `MinNum` 0
- **WHEN** the member is omitted, or `std::nullopt` is the only appended element
- **THEN** the calls return `container_invalid_count`

#### Scenario: Position that cannot be omitted
- **WHEN** a member of an implicit tuple, or a field of the frame, gets `std::nullopt`
- **THEN** compilation fails
