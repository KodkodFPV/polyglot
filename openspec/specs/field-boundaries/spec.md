# field-boundaries Specification

## Purpose

Defines where every field ends: its size policy, the region it may use, how an open-ended field gets its end, and which size and sequence combinations a schema may not contain.

## Requirements

### Requirement: Permitted region
Every field SHALL parse only inside the region that its parent assigns. The end of a region MUST come from the schema and the wire, never from the amount of available input.

#### Scenario: Input beyond the frame
- **GIVEN** a frame with one four-byte field
- **WHEN** the parser receives five bytes
- **THEN** it consumes four bytes

#### Scenario: Root field without a boundary
- **WHEN** a frame's only field is `bytes<size::to_region_end>`
- **THEN** the schema is rejected at compile time

### Requirement: Wire extent and content
A field's wire extent SHALL include its own size prefix or terminator, and its content SHALL exclude them. Container content includes complete child representations, separators, enclosure markers, and escape bytes.

#### Scenario: Prefix outside the content
- **GIVEN** a list with a one-byte size prefix and double-quote enclosures
- **WHEN** the parser receives `05 22 61 62 63 22`
- **THEN** the content is the five bytes after the prefix, and the wire extent is six bytes

### Requirement: Fixed size
`size::fixed<N>` SHALL occupy exactly `N` content bytes. `N` MUST be positive.

#### Scenario: Fixed content
- **GIVEN** `bytes<size::fixed<2>>`
- **WHEN** the parser reaches `41 42 43`
- **THEN** the field holds `41 42`

#### Scenario: [compile-check] Zero width
- **WHEN** a schema uses `size::fixed<0>`
- **THEN** the declaration is rejected

### Requirement: Dynamic size
`size::dynamic<N, Codec>` SHALL read `N` prefix bytes that state the number of content bytes after them. The count excludes the prefix itself. `N` MUST be positive and accepted by the codec, and the codec's type MUST be unsigned.

#### Scenario: Prefix and content
- **GIVEN** `bytes<size::dynamic<1, u8>>`
- **WHEN** the parser reaches `02 41 42`
- **THEN** the field holds `41 42` and occupies three wire bytes

#### Scenario: Prefix that cannot be decoded
- **GIVEN** a one-character decimal prefix
- **WHEN** the prefix byte is `x`
- **THEN** parsing returns `field_invalid_length`

#### Scenario: Size beyond the address range
- **GIVEN** an eight-byte prefix
- **WHEN** all its bytes are `FF`
- **THEN** parsing returns `field_invalid_length`

#### Scenario: Signed prefix codec
- **WHEN** the prefix codec decodes a signed type
- **THEN** the declaration is rejected at compile time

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

### Requirement: Content up to the region end
`size::to_region_end` SHALL consume everything up to the end assigned by the parent, without a prefix or terminator of its own. The schema MUST establish that end independently of the field.

#### Scenario: End from a marker
- **GIVEN** `bytes<size::to_region_end>` followed by `stop<'!'>`
- **WHEN** the parser reaches `00 81 21`
- **THEN** the field holds `00 81`

### Requirement: Empty content
Every size policy except `size::fixed` SHALL permit empty content. `bytes` then holds an empty span, and a `value` codec MUST accept the empty representation. A valid frame still occupies at least one wire byte.

#### Scenario: Empty bytes
- **GIVEN** `bytes` fields with a dynamic, a terminated, and a `to_region_end` size, followed by `stop<'!'>`
- **WHEN** the parser receives `00 2C 21`
- **THEN** all three fields hold an empty span

#### Scenario: Codec that rejects empty input
- **GIVEN** a `value` with a one-byte integer codec and a dynamic size
- **WHEN** the prefix is zero
- **THEN** parsing returns `codec_invalid_size`

### Requirement: Complete use of a slot
A child that receives an exact slot SHALL consume all of it. Unused bytes MUST be reported as `field_invalid_size`. The framing layer never ignores them or invents padding; only padding defined by a codec or an `enumeration` case is accepted.

#### Scenario: Unused slot byte
- **GIVEN** two-byte slots, the second of which holds a field with a one-byte prefix
- **WHEN** that prefix is zero and one more byte fills the slot
- **THEN** parsing returns `field_invalid_size`

### Requirement: to_region_end in slots
Any number of siblings SHALL be allowed to use `to_region_end` under `split::delimited`, because the next separator ends each of them. The interior of an enclosed element has an end of its own as well.

#### Scenario: Several open-ended members
- **GIVEN** a comma-delimited tuple with three `to_region_end` members and a newline terminator
- **WHEN** the parser receives `12,34,56\n`
- **THEN** the members hold `12`, `34`, and `56`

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

### Requirement: to_region_end in implicit lists
Under `split::implicit`, a list of `to_region_end` elements SHALL have `MaxNum == 1`, since nothing separates its repetitions. Nonempty content becomes one position, and empty content has none.

#### Scenario: One position
- **GIVEN** such a list with a one-byte size prefix
- **WHEN** the parser receives `02 41 42`
- **THEN** the list has one element that holds `41 42`

#### Scenario: No positions
- **GIVEN** the same list
- **WHEN** the prefix is zero
- **THEN** the list is empty

#### Scenario: Larger capacity
- **WHEN** such a list declares `MaxNum` as 2
- **THEN** the schema is rejected at compile time

### Requirement: Root end from length
A top-level `to_region_end` field SHALL take its end from a preceding `length` whose range contains it, when the fields after it through `To` have known wire widths. That suffix is reserved. A `length` placed after the field can validate its range but MUST NOT supply its end.

#### Scenario: Suffix inside the range
- **GIVEN** a `length` over a `to_region_end` field and a one-byte field
- **WHEN** the parser receives `03 41 42 55`
- **THEN** the first field holds `41 42` and the second holds `55`

#### Scenario: Later Length
- **WHEN** the only other field is a `length` placed after the `to_region_end` field
- **THEN** the schema is rejected at compile time

#### Scenario: Range that excludes the field
- **WHEN** the preceding `length` covers only itself and there is no marker
- **THEN** the schema is rejected at compile time

### Requirement: Root end from a marker
Without a usable `length`, a top-level `to_region_end` field SHALL take its end from the terminal `stop`, or from the terminal `delimiter` if there is no `stop`, when the fields before that marker have known wire widths. That suffix is reserved.

#### Scenario: Suffix before the marker
- **GIVEN** a `to_region_end` field, a one-byte field, `stop<0x03>`, and `delimiter<0x0A>`
- **WHEN** the parser receives `41 42 55 03 0A`
- **THEN** the first field holds `41 42` and the second holds `55`

#### Scenario: Marker too early for the suffix
- **GIVEN** the same frame
- **WHEN** the parser receives `03 0A`
- **THEN** parsing returns `field_invalid_length`

#### Scenario: Two fields that need one marker
- **WHEN** two `to_region_end` fields precede a `stop` and no `length` covers either
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Length and marker together
- **WHEN** a `length` covers only the first of two `to_region_end` fields before a `stop`
- **THEN** the schema is valid: the first field uses the length and the second uses the marker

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

### Requirement: Sequences in payload data
Apart from `enumeration` cases, payload bytes SHALL NOT be checked at compile time against terminators, separators, or markers. The schema author must choose sequences that occur only where intended, including matches across the join of a value and its terminator.

#### Scenario: Match across a join
- **GIVEN** `bytes` terminated by `aba`
- **WHEN** the value `ab` is followed by its terminator, giving `ababa`
- **THEN** the field is empty, because the first terminator starts at offset zero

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

### Requirement: Known widths and omission
Known-width checks SHALL take omitted positions into account. They compare the smallest and the largest possible content, so a width between them that no combination of elements produces is not detected.

#### Scenario: [compile-check] Omitted members
- **WHEN** a one-byte comma-delimited tuple has two `bytes<size::fixed<8>>` members
- **THEN** the schema is valid, because a single comma omits both members

#### Scenario: Content beyond the maximum
- **WHEN** a five-byte comma-delimited tuple has two one-byte members
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Unreachable width inside the range
- **WHEN** a three-byte comma-delimited tuple has two `bytes<size::fixed<4>>` members
- **THEN** the schema is accepted, although only one, five, and nine bytes can occur

### Requirement: Sizes that a prefix can state
A `dynamic` prefix and a `length` SHALL be able to state the smallest size of their content or range.

#### Scenario: Prefix too small
- **WHEN** a one-byte binary prefix precedes content of at least 256 bytes
- **THEN** the schema is rejected at compile time

#### Scenario: Text prefix too small
- **WHEN** a two-digit decimal prefix precedes content of at least 100 bytes
- **THEN** the schema is rejected at compile time

#### Scenario: Length too small
- **WHEN** a one-byte binary `length` covers a range of at least 256 bytes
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

### Requirement: Header fields before contents
`contents` SHALL NOT count as a field of known wire width, even if all its messages have the same width. A `to_region_end` field before `contents` therefore needs a `length` whose range ends before `contents`.

#### Scenario: Open-ended header field
- **WHEN** a `to_region_end` field precedes `contents` and only a `stop` could supply its end
- **THEN** the schema is rejected at compile time

#### Scenario: Header field with its own length
- **GIVEN** a `length` over a `to_region_end` field, a one-byte command, and `contents`, where command 1 selects a one-byte field
- **WHEN** the parser receives `02 41 42 01 09`
- **THEN** the header field holds `41 42`, and the message value is 9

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

### Requirement: Widths that the schema fixes
An element MUST NOT have the size `to_region_end` where the schema fixes its width: in a slot of `split::fixed<N>`, as the rest that fixed siblings leave of a known content, or as the sole element of a known content under `split::implicit`. It SHALL state this width with `size::fixed` instead. The end of a `to_region_end` element is therefore always found while parsing.

#### Scenario: Open-ended element in a slot
- **WHEN** a slot of `split::fixed<4>` holds an element with the size `to_region_end`
- **THEN** the schema is rejected at compile time

#### Scenario: Open-ended rest of a known content
- **WHEN** an implicit tuple with the size `fixed<6>` holds a `to_region_end` member between two one-byte members
- **THEN** the schema is rejected at compile time

#### Scenario: Open-ended sole element of a known content
- **WHEN** an implicit list with `MaxNum` 1 and the size `fixed<4>` holds a `to_region_end` element
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Width stated by the element
- **WHEN** the same three elements have the sizes `fixed<4>`
- **THEN** the schemas are valid
