# enum-matching Specification

## Purpose

Defines how an `enumeration` element maps a finite set of preset byte sequences to typed values, without a codec.

## Requirements

### Requirement: Enum cases
`enumeration<T, SizePolicy, Cases...>` SHALL match value bytes against its preset cases. Each case has a byte sequence and a value of exactly type `T`, which need not be a C++ enum. At least one case is required.

#### Scenario: Matching case
- **GIVEN** an `enumeration` with the cases `A` for 1 and `OK` for 2 under `size::fixed<4>`
- **WHEN** the field bytes are `4F 4B 00 00`
- **THEN** the field holds the value 2

#### Scenario: No matching case
- **GIVEN** the same field
- **WHEN** the field bytes are `58 00 00 00`
- **THEN** parsing returns `field_invalid_enum`

#### Scenario: [compile-check] Case value of another type
- **WHEN** an `enumeration` of `int` declares a case with an unsigned value
- **THEN** the declaration is rejected

#### Scenario: [compile-check] No cases
- **WHEN** an `enumeration` declares no cases
- **THEN** the declaration is rejected

### Requirement: Boundary before matching
Under every size policy except `size::matched`, the size policy SHALL resolve the value bytes first, and matching MUST NOT change a field's boundary.

#### Scenario: Incomplete field
- **GIVEN** an `enumeration` with the case `OK` under `size::fixed<4>`
- **WHEN** only `4F 4B` has arrived
- **THEN** parsing returns `frame_not_ready`

### Requirement: Fixed-width padding
Under `size::fixed<N>`, a case SHALL match its byte sequence followed by zero bytes through width `N`.

#### Scenario: Nonzero padding
- **GIVEN** an `enumeration` with the case `OK` under `size::fixed<4>`
- **WHEN** the field bytes are `4F 4B 00 01` or `4F 4B 20 20`
- **THEN** parsing returns `field_invalid_enum`

### Requirement: Exact match under other policies
Under every other size policy, the complete value bytes SHALL equal the case, including any zero bytes.

#### Scenario: Trailing zero is significant
- **GIVEN** the cases `41` for 1 and `41 00` for 2 under a dynamic, terminated, or `to_region_end` size
- **WHEN** the value bytes are `41 00`
- **THEN** the field holds the value 2

#### Scenario: Additional zero
- **GIVEN** the same field
- **WHEN** the value bytes are `41 00 00`
- **THEN** parsing returns `field_invalid_enum`

### Requirement: Empty case
A case SHALL be allowed to have an empty byte sequence.

#### Scenario: Empty value bytes
- **GIVEN** an `enumeration` whose only case is empty, under any size policy
- **WHEN** the value bytes are empty, or all zero under `size::fixed`
- **THEN** the field holds the value of that case

### Requirement: Distinct cases
Case values SHALL be unique, and so SHALL their wire representations. Cases that become identical after fixed-width padding are duplicates. A sequence MUST fit a fixed width.

#### Scenario: Repeated value
- **WHEN** two cases have the same value
- **THEN** the declaration is rejected at compile time

#### Scenario: Repeated sequence
- **WHEN** two cases have the same byte sequence
- **THEN** the declaration is rejected at compile time

#### Scenario: Same representation after padding
- **WHEN** the cases `41` and `41 00 00` are declared under `size::fixed<4>`
- **THEN** the declaration is rejected at compile time

#### Scenario: Case wider than the field
- **WHEN** a three-byte case is declared under `size::fixed<2>`
- **THEN** the declaration is rejected at compile time

### Requirement: Cases and terminators
Under `size::terminated`, a case SHALL NOT complete the terminator early, alone or together with the terminator that follows it.

#### Scenario: Terminator inside a case
- **WHEN** the case `A;B` is declared under `size::terminated<';'>`
- **THEN** the declaration is rejected at compile time

#### Scenario: Terminator across the join
- **WHEN** the case `AB` is declared under a terminator `ABA`
- **THEN** the declaration is rejected at compile time

### Requirement: Longest matching case
Under `size::matched`, an `enumeration` field SHALL hold the longest case that the input at its position starts with, and occupy exactly the bytes of that case. The order of the declarations has no effect. The choice MUST NOT be revised when a later field fails.

#### Scenario: Cases of different lengths
- **GIVEN** an `enumeration` with the cases `OK` for 1 and `+CREG: ` for 2, followed by a one-byte field
- **WHEN** the parser receives `4F 4B 07` and then `2B 43 52 45 47 3A 20 07`
- **THEN** the `enumeration` holds 1 and then 2, and the next field holds 7 both times

#### Scenario: Case that starts with another one
- **GIVEN** an `enumeration` with the cases `A` for 1 and `AB` for 2, declared in either order
- **WHEN** the parser receives `41 42` and then `41 58`
- **THEN** the field holds 2 and then 1

#### Scenario: Later field fails
- **GIVEN** an `enumeration` with the cases `A` and `AB`, followed by `stop<'B'>`
- **WHEN** the parser receives `41 42 43`
- **THEN** parsing returns `field_invalid_stop`, and the shorter case is not tried

### Requirement: Waiting for a case
Under `size::matched`, parsing SHALL return `frame_not_ready` while a case that is longer than the received bytes agrees with all of them and fits the region of the field. Otherwise the result MUST be decided without more input.

#### Scenario: Complete at once
- **GIVEN** an `enumeration` with the cases `OK` and `+CREG: `
- **WHEN** only `4F 4B` has arrived
- **THEN** the field holds the case `OK`

#### Scenario: Undecided input
- **GIVEN** an `enumeration` with the cases `+CREG` and `+CSQ`
- **WHEN** nothing or only `2B 43` has arrived
- **THEN** parsing returns `frame_not_ready`

#### Scenario: Longer case still possible
- **GIVEN** an `enumeration` with the cases `A` and `AB`
- **WHEN** only `41` has arrived
- **THEN** parsing returns `frame_not_ready`

#### Scenario: Longer case beyond the region
- **GIVEN** a `length` over an `enumeration` with the cases `A` and `AB`
- **WHEN** the length states one byte and `41` has arrived
- **THEN** the field holds the case `A`

### Requirement: No possible case
Under `size::matched`, parsing SHALL return `field_invalid_enum` as soon as no case can match the received bytes inside the region of the field.

#### Scenario: Unlisted input
- **GIVEN** an `enumeration` with the cases `+CREG` and `+CSQ`
- **WHEN** only `2B 58` has arrived
- **THEN** parsing returns `field_invalid_enum`

#### Scenario: Case cut off by the region
- **GIVEN** a `length` over an `enumeration` whose only case is `AB`
- **WHEN** the length states one byte and `41` has arrived
- **THEN** parsing returns `field_invalid_enum`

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

### Requirement: Cases and surrounding sequences
Under `size::to_region_end`, a case SHALL NOT contain a sequence that may end the `enumeration`. A case, also of a first member further in, MUST NOT make a position look omitted or ended: under `delimited` or in a list, it must not start with the separator, nor hold an end where that end is tested. Cases behind a prefix or an opening marker are free of this. Zero padding and sequences that start inside a case and end after it are not checked.

#### Scenario: Terminator of the container
- **WHEN** a tuple terminated by `\r\n` holds an `enumeration` with the case `OK\r\n` under `size::to_region_end`
- **THEN** the schema is rejected at compile time

#### Scenario: Separator of the container
- **WHEN** a comma-delimited tuple holds an `enumeration` with the case `A,B` under `size::to_region_end`
- **THEN** the schema is rejected at compile time

#### Scenario: Case that starts with the separator
- **WHEN** a comma-delimited tuple holds an `enumeration` with the case `,A` under `size::matched` or `size::fixed<2>`
- **THEN** the schema is rejected at compile time

#### Scenario: Case that starts with the end of a list
- **WHEN** a `to_region_end` list of `enumeration` elements with the case `\nA` under `size::matched` precedes `stop<'\n'>`
- **THEN** the schema is rejected at compile time

#### Scenario: Case of a first member
- **WHEN** an implicit list terminated by `\n` holds fixed tuples whose first member is an `enumeration` with the case `\nA` under `size::matched`
- **THEN** the schema is rejected at compile time

#### Scenario: Separator inside a matched case
- **GIVEN** a comma-delimited tuple of an `enumeration` with the cases `A` and `A,B` under `size::matched`, and a second member
- **WHEN** the content is `A,B,1` and then `A,1`
- **THEN** the field holds the second case and then the first

#### Scenario: Scanned stop
- **WHEN** an `enumeration` with the case `OK\r\n` under `size::to_region_end` precedes `stop<'\r', '\n'>`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Case before the scan starts
- **WHEN** an `enumeration` with the case `OK\r\n` under `size::matched` precedes a `to_region_end` field and `stop<'\r', '\n'>`
- **THEN** the schema is valid

#### Scenario: [compile-check] Stop at a known position
- **WHEN** a `length` bounds an `enumeration` with the case `OK\r\n` under `size::to_region_end` before `stop<'\r', '\n'>`
- **THEN** the schema is valid

#### Scenario: Separator inside an enclosure
- **GIVEN** a comma-delimited tuple that holds a quotable `enumeration` with the cases `A` and `A,B`
- **WHEN** the member is `"A,B"` and then `A`
- **THEN** the field holds the second case and then the first
