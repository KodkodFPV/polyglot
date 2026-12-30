# Spec Delta

## MODIFIED Requirements

### Requirement: Longest matching case
Under `size::matched`, an `enumeration` field SHALL hold the longest case that the input at its position starts with, and occupy exactly the bytes of that case. The order of the declarations has no effect. The choice MUST NOT be revised when a later field fails.

#### Scenario: Cases of different lengths
- **GIVEN** an `enumeration` with the cases `OK` for 1 and `+CREG: ` for 2, followed by a one-byte field
- **WHEN** the decoder receives `4F 4B 07` and then `2B 43 52 45 47 3A 20 07`
- **THEN** the `enumeration` holds 1 and then 2, and the next field holds 7 both times

#### Scenario: Case that starts with another one
- **GIVEN** an `enumeration` with the cases `A` for 1 and `AB` for 2, declared in either order
- **WHEN** the decoder receives `41 42` and then `41 58`
- **THEN** the field holds 2 and then 1

#### Scenario: Later field fails
- **GIVEN** an `enumeration` with the cases `A` and `AB`, followed by `stop<'B'>`
- **WHEN** the decoder receives `41 42 43`
- **THEN** parsing returns `field_invalid_stop`, and the shorter case is not tried

### Requirement: Empty case that matches
Under `size::matched`, an empty case SHALL match, without occupying any bytes, when no other case can match. The next member of an implicit tuple then starts in its place. A schema MUST be rejected if its frame could then occupy no bytes. This is decided from the shortest case of each `enumeration`, even for a message that only a longer case selects.

#### Scenario: Unlisted key is delivered
- **GIVEN** an `enumeration` with the cases `+CSQ: ` for 1 and the empty case for 0, followed by a `size::implicit` field and `stop<'\r', '\n'>`
- **WHEN** the decoder receives `+CXY\r\n`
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
- **GIVEN** a `size::implicit` comma-delimited list of implicit tuples, each with an `enumeration` with the cases `A` and empty and a member quoted with `"`, then a two-byte field, and `stop<'\n'>`
- **WHEN** the decoder receives `"a\nb"XY\n` or `A"q","\nb"XY\n`
- **THEN** the quoted members are `a\nb`, then `q` and `\nb`, and the two-byte field holds `XY`
