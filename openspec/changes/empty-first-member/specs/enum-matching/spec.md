# Spec Delta

## MODIFIED Requirements

### Requirement: Empty case under matched
Under `size::matched`, an empty case SHALL match, without occupying any bytes, when no other case can match. The next member of an implicit tuple then starts in its place, also where opening markers and cases are tested. A schema MUST be rejected if its frame could then occupy no bytes. This is decided from the shortest case of each `enumeration`, even for a message that only a longer case selects.

#### Scenario: Unlisted key is delivered
- **GIVEN** an `enumeration` with the cases `+CSQ: ` for 1 and the empty case for 0, followed by a `to_region_end` field and `stop<'\r', '\n'>`
- **WHEN** the parser receives `+CXY\r\n`
- **THEN** the `enumeration` holds 0, and the next field holds `+CXY`

#### Scenario: Other case still possible
- **GIVEN** the same frame
- **WHEN** only `+CS` has arrived
- **THEN** parsing returns `frame_not_ready`

#### Scenario: Frame that could be empty
- **WHEN** the only field of a frame is an `enumeration` with an empty case under `size::matched`
- **THEN** the schema is rejected at compile time

#### Scenario: Message that could leave the frame empty
- **WHEN** a frame holds only such an `enumeration` and `contents` with a message without fields
- **THEN** the schema is rejected at compile time

#### Scenario: Enclosure behind an empty case
- **GIVEN** a `to_region_end` comma-delimited list of implicit tuples, each with an `enumeration` with the cases `A` and empty and a member quoted with `"`, then a two-byte field, and `stop<'\n'>`
- **WHEN** the parser receives `"a\nb"XY\n` or `A"q","\nb"XY\n`
- **THEN** the quoted members are `a\nb`, then `q` and `\nb`, and the two-byte field holds `XY`

#### Scenario: Conflicting marker behind an empty case
- **WHEN** a comma-delimited list of the same tuples is terminated by `"`
- **THEN** the schema is rejected at compile time

#### Scenario: Conflicting case behind an empty case
- **WHEN** a member of a comma-delimited tuple is an implicit tuple of an `enumeration` with the cases `A` and empty and one with the case `,B`, both under `size::matched`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] No empty case
- **WHEN** the first `enumeration` of either rejected schema has only the case `A`
- **THEN** the schema is valid
