# Spec Delta

## ADDED Requirements

### Requirement: Empty case that matches
Under `size::matched`, an empty case SHALL match, without occupying any bytes, when no other case can match. The next member of an implicit tuple then starts in its place. A schema MUST be rejected if its frame could then occupy no bytes. This is decided from the shortest case of each `enumeration`, even for a message that only a longer case selects.

#### Scenario: Unlisted key is delivered
- **GIVEN** an `enumeration` with the cases `+CSQ: ` for 1 and the empty case for 0, followed by a `size::implicit` field and `stop<'\r', '\n'>`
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
- **GIVEN** a `size::implicit` comma-delimited list of implicit tuples, each with an `enumeration` with the cases `A` and empty and a member quoted with `"`, then a two-byte field, and `stop<'\n'>`
- **WHEN** the parser receives `"a\nb"XY\n` or `A"q","\nb"XY\n`
- **THEN** the quoted members are `a\nb`, then `q` and `\nb`, and the two-byte field holds `XY`

### Requirement: Cases and sequences around them
Under `size::implicit`, a case SHALL NOT contain a sequence that may end the `enumeration`. Under `delimited`, and in a list that does not end by its count, a case MUST NOT start with a separator or an end that is tested where its `enumeration` starts. Cases behind a prefix or an opening marker are free of this. The sequences that may end a `quotable` container, zero padding, a first member further in, and sequences that start inside a case and end after it are not checked.

#### Scenario: Terminator of the container
- **WHEN** a tuple terminated by `\r\n` holds an `enumeration` with the case `OK\r\n` under `size::implicit`
- **THEN** the schema is rejected at compile time

#### Scenario: Separator of the container
- **WHEN** a comma-delimited tuple holds an `enumeration` with the case `A,B` under `size::implicit`
- **THEN** the schema is rejected at compile time

#### Scenario: Case that starts with the separator
- **WHEN** a comma-delimited tuple holds an `enumeration` with the case `,A` under `size::matched` or `size::fixed<2>`
- **THEN** the schema is rejected at compile time

#### Scenario: Case that starts with the end of a list
- **WHEN** a `size::implicit` list of `enumeration` elements with the case `\nA` under `size::matched` precedes `stop<'\n'>`
- **THEN** the schema is rejected at compile time

#### Scenario: Separator inside a matched case
- **GIVEN** a comma-delimited tuple of an `enumeration` with the cases `A` and `A,B` under `size::matched`, and a second member
- **WHEN** the content is `A,B,1` and then `A,1`
- **THEN** the field holds the second case and then the first

#### Scenario: Scanned stop
- **WHEN** an `enumeration` with the case `OK\r\n` under `size::implicit` precedes `stop<'\r', '\n'>`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Case before the scan starts
- **WHEN** an `enumeration` with the case `OK\r\n` under `size::matched` precedes a `size::implicit` field and `stop<'\r', '\n'>`
- **THEN** the schema is valid

#### Scenario: [compile-check] Stop at a known position
- **WHEN** a `length` bounds an `enumeration` with the case `OK\r\n` under `size::implicit` before `stop<'\r', '\n'>`
- **THEN** the schema is valid

#### Scenario: Separator inside an enclosure
- **GIVEN** a comma-delimited tuple that holds a quotable `enumeration` with the cases `A` and `A,B`
- **WHEN** the member is `"A,B"` and then `A`
- **THEN** the field holds the second case and then the first

## MODIFIED Requirements

### Requirement: Exact match under other policies
Under every other size policy, the complete value bytes SHALL equal the case, including any zero bytes.

#### Scenario: Trailing zero is significant
- **GIVEN** the cases `41` for 1 and `41 00` for 2 under a dynamic, terminated, or `size::implicit` size
- **WHEN** the value bytes are `41 00`
- **THEN** the field holds the value 2

#### Scenario: Additional zero
- **GIVEN** the same field
- **WHEN** the value bytes are `41 00 00`
- **THEN** parsing returns `field_invalid_enum`

## REMOVED Requirements

### Requirement: Empty case under matched
**Reason**: Opening markers and cases behind an empty case are no longer compared with the sequences around them. "Empty case that matches" replaces it.
**Migration**: None.

### Requirement: Cases and surrounding sequences
**Reason**: Only the `enumeration` that starts at a position is compared with the sequences tested there, not a first member further in. "Cases and sequences around them" replaces it.
**Migration**: None.
