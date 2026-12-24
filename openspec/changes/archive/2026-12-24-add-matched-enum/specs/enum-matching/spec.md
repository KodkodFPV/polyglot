# Spec Delta

## ADDED Requirements

### Requirement: Longest matching case
Under `size::Matched`, an `Enum` field SHALL hold the longest case that the input at its position starts with, and occupy exactly the bytes of that case. The order of the declarations has no effect. The choice MUST NOT be revised when a later field fails.

#### Scenario: Cases of different lengths
- **GIVEN** an `Enum` with the cases `OK` for 1 and `+CREG: ` for 2, followed by a one-byte field
- **WHEN** the parser receives `4F 4B 07` and then `2B 43 52 45 47 3A 20 07`
- **THEN** the `Enum` holds 1 and then 2, and the next field holds 7 both times

#### Scenario: Case that starts with another one
- **GIVEN** an `Enum` with the cases `A` for 1 and `AB` for 2, declared in either order
- **WHEN** the parser receives `41 42` and then `41 58`
- **THEN** the field holds 2 and then 1

#### Scenario: Later field fails
- **GIVEN** an `Enum` with the cases `A` and `AB`, followed by `Stop<'B'>`
- **WHEN** the parser receives `41 42 43`
- **THEN** parsing returns `FieldInvalidStop`, and the shorter case is not tried

### Requirement: Waiting for a case
Under `size::Matched`, parsing SHALL return `FrameNotReady` while a case that is longer than the received bytes agrees with all of them and fits the region of the field. Otherwise the result MUST be decided without more input.

#### Scenario: Complete at once
- **GIVEN** an `Enum` with the cases `OK` and `+CREG: `
- **WHEN** only `4F 4B` has arrived
- **THEN** the field holds the case `OK`

#### Scenario: Undecided input
- **GIVEN** an `Enum` with the cases `+CREG` and `+CSQ`
- **WHEN** nothing or only `2B 43` has arrived
- **THEN** parsing returns `FrameNotReady`

#### Scenario: Longer case still possible
- **GIVEN** an `Enum` with the cases `A` and `AB`
- **WHEN** only `41` has arrived
- **THEN** parsing returns `FrameNotReady`

#### Scenario: Longer case beyond the region
- **GIVEN** a `Length` over an `Enum` with the cases `A` and `AB`
- **WHEN** the length states one byte and `41` has arrived
- **THEN** the field holds the case `A`

### Requirement: No possible case
Under `size::Matched`, parsing SHALL return `FieldInvalidEnum` as soon as no case can match the received bytes inside the region of the field.

#### Scenario: Unlisted input
- **GIVEN** an `Enum` with the cases `+CREG` and `+CSQ`
- **WHEN** only `2B 58` has arrived
- **THEN** parsing returns `FieldInvalidEnum`

#### Scenario: Case cut off by the region
- **GIVEN** a `Length` over an `Enum` whose only case is `AB`
- **WHEN** the length states one byte and `41` has arrived
- **THEN** parsing returns `FieldInvalidEnum`

### Requirement: Empty case under Matched
Under `size::Matched`, an empty case SHALL match, without occupying any bytes, when no other case can match. A schema MUST be rejected if its frame could then occupy no bytes. This is decided from the shortest case of each `Enum`, even for a message that only a longer case selects.

#### Scenario: Unlisted key is delivered
- **GIVEN** an `Enum` with the cases `+CSQ: ` for 1 and the empty case for 0, followed by a `ToRegionEnd` field and `Stop<'\r', '\n'>`
- **WHEN** the parser receives `+CXY\r\n`
- **THEN** the `Enum` holds 0, and the next field holds `+CXY`

#### Scenario: Other case still possible
- **GIVEN** the same frame
- **WHEN** only `+CS` has arrived
- **THEN** parsing returns `FrameNotReady`

#### Scenario: Frame that could be empty
- **WHEN** the only field of a frame is an `Enum` with an empty case under `size::Matched`
- **THEN** the schema is rejected at compile time

#### Scenario: Message that could leave the frame empty
- **WHEN** a frame holds only such an `Enum` and `Contents` with a message without fields
- **THEN** the schema is rejected at compile time

### Requirement: Cases and surrounding sequences
Under every size policy, the declared bytes of a case SHALL NOT contain a terminator or separator of an enclosing container, or a marker that is searched for to find the end of its region, because the region would end before the case does. A separator that an enclosure of its own container can hide imposes no such restriction. Zero padding is not checked, and neither is a sequence that starts inside a case and ends after it.

#### Scenario: Terminator of the container
- **WHEN** a tuple terminated by `\r\n` holds an `Enum` with the case `OK\r\n` under `size::Matched` or `size::Fixed<4>`
- **THEN** the schema is rejected at compile time

#### Scenario: Separator of the container
- **WHEN** a comma-delimited tuple holds an `Enum` with the case `A,B`
- **THEN** the schema is rejected at compile time

#### Scenario: Scanned stop
- **WHEN** an `Enum` with the case `OK\r\n` under `size::ToRegionEnd` precedes `Stop<'\r', '\n'>`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Case before the scan starts
- **WHEN** an `Enum` with the case `OK\r\n` under `size::Matched` precedes a `ToRegionEnd` field and `Stop<'\r', '\n'>`
- **THEN** the schema is valid

#### Scenario: [compile-check] Stop at a known position
- **WHEN** a `Length` bounds an `Enum` with the case `OK\r\n` under `size::ToRegionEnd` before `Stop<'\r', '\n'>`
- **THEN** the schema is valid

#### Scenario: Separator inside an enclosure
- **GIVEN** a quoted comma-delimited tuple that holds an `Enum` with the case `A,B`
- **WHEN** the parser receives the case enclosed in quotes
- **THEN** the field holds that case

## MODIFIED Requirements

### Requirement: Boundary before matching
Under every size policy except `size::Matched`, the size policy SHALL resolve the value bytes first, and matching MUST NOT change a field's boundary.

#### Scenario: Incomplete field
- **GIVEN** an `Enum` with the case `OK` under `size::Fixed<4>`
- **WHEN** only `4F 4B` has arrived
- **THEN** parsing returns `FrameNotReady`
