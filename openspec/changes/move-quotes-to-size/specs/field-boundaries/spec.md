# Spec Delta

## MODIFIED Requirements

### Requirement: Terminated size
`size::terminated<Bytes...>` SHALL end a `bytes`, `value`, or `enumeration` at the first complete occurrence of its sequence. A `tuple` or `list` ends where the sequence stands at a place where the container tests for its end, so an occurrence inside an element that ends by another rule is content. The terminator is consumed and MUST NOT be empty.

#### Scenario: First occurrence
- **GIVEN** `bytes<size::terminated<','>>` followed by a `delimiter<','>`
- **WHEN** the parser receives `A,,B,`
- **THEN** the field holds `A`, the second comma is the delimiter, and the frame occupies three bytes

#### Scenario: Occurrence inside an element
- **GIVEN** a tuple of a two-byte member and a `to_region_end` member, terminated by a newline
- **WHEN** the parser receives `a\nbc\n`
- **THEN** the members hold `a\n` and `bc`

#### Scenario: [compile-check] Empty terminator
- **WHEN** a schema uses `size::terminated<>`
- **THEN** the declaration is rejected

### Requirement: to_region_end in implicit tuples
Under `split::implicit`, a `to_region_end` member SHALL be followed only by members with statically known wire widths. The parent reserves that suffix first. Only `size::fixed` gives a known width. The same holds for a `quotable` member.

#### Scenario: Reserved suffix
- **GIVEN** a prefixed tuple with a `to_region_end` member followed by a one-byte member
- **WHEN** the content is `41 42 55`
- **THEN** the first member holds `41 42` and the second holds `55`

#### Scenario: Content shorter than the suffix
- **GIVEN** the same tuple
- **WHEN** the content is empty
- **THEN** parsing returns `field_invalid_size`

#### Scenario: Suffix of unknown width
- **WHEN** the member after `to_region_end` has a dynamic size
- **THEN** the schema is rejected at compile time

#### Scenario: Suffix under an enclosure
- **WHEN** the member after `to_region_end` has a `quoted` size
- **THEN** the schema is rejected at compile time

### Requirement: Marker search
A marker that supplies an end SHALL end a `bytes`, `value`, or `enumeration` at its first complete occurrence, without backtracking to a later one. In a container it is one of the sequences that may end its elements. When a `length` supplies the end, the marker MUST be checked at its resulting position instead of being searched for.

#### Scenario: Marker byte inside the payload
- **GIVEN** a `to_region_end` field, a one-byte field, `stop<0x03>`, and `delimiter<0x0A>`
- **WHEN** the parser receives `41 03 42 55 03 0A`
- **THEN** the first `03` ends the region, and parsing returns `field_invalid_delimiter`

#### Scenario: Marker bytes inside a bounded list
- **GIVEN** `length<1, 1, 1, u8>`, a list of zero-terminated elements, and `stop<0>`
- **WHEN** the parser receives `04 41 00 42 00 00`
- **THEN** the list occupies four bytes, and the last byte is the stop

#### Scenario: Marker byte inside a record
- **GIVEN** a `to_region_end` list of three-byte records and `stop<0>`
- **WHEN** the parser receives `01 00 02 00`
- **THEN** the list has one record, and the last byte is the stop

### Requirement: Separator conflicts
The separator of a container with more than one position SHALL NOT start with a sequence that may end the container, because that end would always win. If fields of `r` bytes are reserved between the container and that sequence, it MUST NOT occur at any offset from 0 through `r` of the separator. A container whose end is known, or that may be enclosed, is free of this rule.

#### Scenario: Separator equal to the terminator
- **WHEN** a tuple terminated by `\n` separates two members with `\n`
- **THEN** the schema is rejected at compile time

#### Scenario: Separator contains the own terminator
- **GIVEN** a tuple terminated by `\n` that separates two members with `\r\n`
- **WHEN** the parser receives `a\r\nb\n`
- **THEN** the members hold `a` and `b`

#### Scenario: Reserved field before the marker
- **WHEN** a `to_region_end` list separated by `\r\n` precedes a one-byte field and `stop<'\n'>`
- **THEN** the schema is rejected at compile time

#### Scenario: Same separator at two levels
- **WHEN** a comma-delimited tuple holds a comma-delimited list with the size `to_region_end`
- **THEN** the schema is rejected at compile time

#### Scenario: Same separator in an enclosure
- **GIVEN** the same tuple, whose list is quotable
- **WHEN** the list is enclosed in the content `12,"1,2,3",34`
- **THEN** the list holds `1`, `2`, and `3`

#### Scenario: Element terminator equals the separator
- **GIVEN** a list separated by `;` whose elements are terminated by `;`
- **WHEN** the content is `a;;b;`
- **THEN** the elements are `a` and `b`

#### Scenario: [compile-check] Single position
- **WHEN** a list with `MaxNum` 1 has the same separator and terminator
- **THEN** the schema is valid, because the separator never occurs

### Requirement: Known widths
An element SHALL be able to fill the width that its parents fix: a slot, a fixed-size container, or what fixed siblings leave of it. Nested content, codec widths, and enum cases count. A `quoted` element fits if its interior fits the width without the markers of one of its quotes. A `quotable` one may also fit the whole width.

#### Scenario: Child narrower than its slot
- **WHEN** an eight-byte slot holds `bytes<size::fixed<3>>`
- **THEN** the schema is rejected at compile time

#### Scenario: Members that cannot fill the container
- **WHEN** a three-byte implicit tuple has two one-byte members
- **THEN** the schema is rejected at compile time

#### Scenario: Codec that does not accept the slot width
- **WHEN** a two-byte slot holds a `to_region_end` value whose codec accepts one byte
- **THEN** the schema is rejected at compile time

#### Scenario: No enum case of the slot width
- **WHEN** a two-byte slot holds a `to_region_end` enum with cases of one and three bytes
- **THEN** the schema is rejected at compile time

#### Scenario: Quoted child that fits neither form
- **WHEN** a five-byte slot holds a quotable value whose codec accepts one byte, and both markers have one byte
- **THEN** the schema is rejected at compile time

### Requirement: Fields inside a message
The fields of a `content` SHALL follow every boundary rule for top-level fields, as if they stood in the frame in place of `contents`. The schema MUST be valid for each listed message, and each message MAY get its end in a different way.

#### Scenario: Message that ends itself
- **GIVEN** a frame with `contents` and `stop<0x03>`, and a message that is `bytes` with a one-byte size prefix
- **WHEN** the parser receives the message `02 03 41` followed by `03`
- **THEN** the message holds `03 41`, because the stop is checked after it and not searched for

#### Scenario: Message that ends at the marker
- **GIVEN** the same frame with a message that is `bytes<size::to_region_end>`
- **WHEN** the parser receives the message `41 42` followed by `03`
- **THEN** the message holds `41 42`

#### Scenario: Suffix inside a message
- **GIVEN** a `length` over `contents`, and a message with a `to_region_end` field followed by a one-byte field
- **WHEN** the length is 3 and the message bytes are `41 42 55`
- **THEN** the first field holds `41 42` and the second holds `55`

#### Scenario: Message shorter than the length
- **GIVEN** a `length` over `contents`, and a message with one two-byte field
- **WHEN** the length states three bytes
- **THEN** parsing returns `field_invalid_length`

#### Scenario: Message without a boundary
- **WHEN** a message holds a `to_region_end` field, and the frame has neither a preceding `length` over `contents` nor a terminal marker
- **THEN** the schema is rejected at compile time, even if its other messages are valid

#### Scenario: Message too large for the length
- **WHEN** a one-byte binary `length` covers `contents`, and one message needs at least 256 bytes
- **THEN** the schema is rejected at compile time

#### Scenario: Terminator in a message contains a scanned marker
- **GIVEN** a message before `stop<0xAA, 0x00>` that is a `to_region_end` tuple with one element terminated by `BB AA 00`, and no `length` covers it
- **WHEN** the parser receives the message `41 BB AA 00` followed by `AA 00`
- **THEN** the element holds `41`

### Requirement: Matched size
`size::matched` SHALL end a field after the `enumeration` case that matches, without a prefix or terminator of its own. Only `enumeration` accepts it. Its width MUST NOT count as known, even if all cases have the same length.

#### Scenario: Matched field inside a length
- **GIVEN** a `length` over an `enumeration` with the cases `A` and `BCD` under `size::matched` and a `to_region_end` field
- **WHEN** the parser receives `05 42 43 44 31 32`
- **THEN** the `enumeration` holds the case `BCD`, and the second field holds `31 32`

#### Scenario: Matched field that leaves slot bytes
- **GIVEN** a comma-delimited tuple with a newline terminator that holds an `enumeration` with the case `OK` under `size::matched` and a second member
- **WHEN** the parser receives `OK1,2\n`
- **THEN** parsing returns `field_invalid_separator`

#### Scenario: Matched field after an open-ended one
- **WHEN** a `to_region_end` field precedes an `enumeration` with the cases `A` and `B` under `size::matched` and a `stop`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Other elements
- **WHEN** `bytes`, a `value`, a `tuple`, or a `list` uses `size::matched`
- **THEN** the declaration is rejected

## REMOVED Requirements

### Requirement: Nested terminators
**Reason**: An outer container no longer searches the bytes of its elements, so a nested terminator cannot be mistaken for the outer one.
**Migration**: None. See "End of a container" in `container-splitting`.

### Requirement: Terminators and scanned markers
**Reason**: A marker is no longer searched for inside a container, only inside a `to_region_end` element and the fixed members reserved behind it.
**Migration**: None.

### Requirement: Separators behind an enclosure
**Reason**: `split::quoted` no longer exists. "Separator conflicts" covers containers that may be enclosed.
**Migration**: None.
