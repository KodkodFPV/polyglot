# field-boundaries Specification

## Purpose

Defines where every field ends: its size policy, the region it may use, how an open-ended field gets its end, and which size and sequence combinations a schema may not contain.

## Requirements

### Requirement: Permitted region
Every field SHALL parse only inside the region that its parent assigns. The end of a region MUST come from the schema and the wire, never from the amount of available input.

#### Scenario: Input beyond the frame
- **GIVEN** a frame with one four-byte field
- **WHEN** the decoder receives five bytes
- **THEN** it consumes four bytes

#### Scenario: Root field without a boundary
- **WHEN** a frame's only field is `bytes<size::implicit>`
- **THEN** the schema is rejected at compile time

### Requirement: Wire extent and content
A field's wire extent SHALL include its own size prefix or terminator, and its content SHALL exclude them. Container content includes complete child representations, separators, enclosure markers, and escape bytes.

#### Scenario: Prefix outside the content
- **GIVEN** a list with a one-byte size prefix and double-quote enclosures
- **WHEN** the decoder receives `05 22 61 62 63 22`
- **THEN** the content is the five bytes after the prefix, and the wire extent is six bytes

### Requirement: Fixed size
`size::fixed<N>` SHALL occupy exactly `N` content bytes. `N` MUST be positive.

#### Scenario: Fixed content
- **GIVEN** `bytes<size::fixed<2>>`
- **WHEN** the decoder reaches `41 42 43`
- **THEN** the field holds `41 42`

#### Scenario: [compile-check] Zero width
- **WHEN** a schema uses `size::fixed<0>`
- **THEN** the declaration is rejected

### Requirement: Dynamic size
`size::dynamic<N, Codec>` SHALL read `N` prefix bytes that state the number of content bytes after them. The count excludes the prefix itself. `N` MUST be positive and accepted by the codec, and the codec's type MUST be unsigned.

#### Scenario: Prefix and content
- **GIVEN** `bytes<size::dynamic<1, u8>>`
- **WHEN** the decoder reaches `02 41 42`
- **THEN** the field holds `41 42` and occupies three wire bytes

#### Scenario: Prefix that cannot be decoded
- **GIVEN** a one-character decimal prefix
- **WHEN** the prefix byte is `x`
- **THEN** parsing returns `codec::invalid_character`, the error of the codec

#### Scenario: Size beyond the address range
- **GIVEN** an eight-byte prefix
- **WHEN** all its bytes are `FF`
- **THEN** parsing returns `field::invalid_length`

#### Scenario: Signed prefix codec
- **WHEN** the prefix codec decodes a signed type
- **THEN** the declaration is rejected at compile time

### Requirement: Terminated size
`size::terminated<Bytes...>` SHALL end a `bytes`, `value`, or `enumeration` at the first complete occurrence of its sequence. In a `tuple` or `list`, the sequence ends only open elements and the container itself, so an occurrence inside a closed element is content. The terminator is consumed and MUST NOT be empty.

#### Scenario: First occurrence
- **GIVEN** `bytes<size::terminated<','>>` followed by a `delimiter<','>`
- **WHEN** the decoder receives `A,,B,`
- **THEN** the field holds `A`, the second comma is the delimiter, and the frame occupies three bytes

#### Scenario: Occurrence inside an element
- **GIVEN** a tuple of a two-byte member and a `size::implicit` member, terminated by a newline
- **WHEN** the decoder receives `a\nbc\n`
- **THEN** the members hold `a\n` and `bc`

#### Scenario: [compile-check] Empty terminator
- **WHEN** a schema uses `size::terminated<>`
- **THEN** the declaration is rejected

### Requirement: Implicit size
`size::implicit` SHALL mean that no bytes on the wire state the size. A closed container ends behind its last element. An open element takes everything up to the nearest sequence that may end it, or up to a known end if that comes first. The schema MUST establish such an end independently of the element.

#### Scenario: End from a marker
- **GIVEN** `bytes<size::implicit>` followed by `stop<'!'>`
- **WHEN** the decoder reaches `00 81 21`
- **THEN** the field holds `00 81`

#### Scenario: Tuple behind its last member
- **GIVEN** a frame of an implicit tuple with `size::implicit`, which holds a one-byte and a two-byte member, and a one-byte field
- **WHEN** the decoder receives `41 42 43 44`
- **THEN** the members hold `41` and `42 43`, and the field holds `44`

### Requirement: Empty content
Every size policy except `size::fixed` SHALL permit empty content. `bytes` then holds an empty span, and a `value` codec MUST accept the empty representation. A valid frame still occupies at least one wire byte.

#### Scenario: Empty bytes
- **GIVEN** `bytes` fields with a dynamic, a terminated, and a `size::implicit` size, followed by `stop<'!'>`
- **WHEN** the decoder receives `00 2C 21`
- **THEN** all three fields hold an empty span

#### Scenario: Codec that rejects empty input
- **GIVEN** a `value` with a one-byte integer codec and a dynamic size
- **WHEN** the prefix is zero
- **THEN** parsing returns `codec::invalid_size`

### Requirement: Implicit size under delimited
Under `split::delimited`, any number of siblings SHALL be allowed to be open, because the next separator ends each of them.

#### Scenario: Several open-ended members
- **GIVEN** a comma-delimited tuple with three `size::implicit` members and a newline terminator
- **WHEN** the decoder receives `12,34,56\n`
- **THEN** the members hold `12`, `34`, and `56`

### Requirement: Fields behind an open member
Under `split::implicit`, an open member SHALL be followed only by members of a known wire width, and the parent reserves these bytes. The width is known for the size `fixed`, for framing fields, and for a closed container with `size::implicit` whose elements all have a known width. The same holds for the fields of a message and of a frame.

#### Scenario: Reserved suffix
- **GIVEN** a prefixed tuple with a `size::implicit` member followed by a one-byte member
- **WHEN** the content is `41 42 55`
- **THEN** the first member holds `41 42` and the second holds `55`

#### Scenario: Content shorter than the suffix
- **GIVEN** the same tuple
- **WHEN** the content is empty
- **THEN** parsing returns `decoder::invalid_size`

#### Scenario: Suffix of unknown width
- **WHEN** the member after `size::implicit` has a dynamic size
- **THEN** the schema is rejected at compile time

#### Scenario: Suffix under an enclosure
- **WHEN** the member after `size::implicit` has a `quoted` size
- **THEN** the schema is rejected at compile time

#### Scenario: Suffix of a tuple
- **GIVEN** a prefixed tuple with an open member followed by a `size::implicit` tuple of two one-byte members
- **WHEN** the content is `41 42 55 56`
- **THEN** the first member holds `41 42`, and the inner members hold `55` and `56`

### Requirement: Root end from length
A top-level `size::implicit` field SHALL take its end from a preceding `length` whose range contains it, when the fields after it through `To` have known wire widths. That suffix is reserved. A `length` placed after the field can validate its range but MUST NOT supply its end.

#### Scenario: Suffix inside the range
- **GIVEN** a `length` over a `size::implicit` field and a one-byte field
- **WHEN** the decoder receives `03 41 42 55`
- **THEN** the first field holds `41 42` and the second holds `55`

#### Scenario: Later Length
- **WHEN** the only other field is a `length` placed after the `size::implicit` field
- **THEN** the schema is rejected at compile time

#### Scenario: Range that excludes the field
- **WHEN** the preceding `length` covers only itself and there is no marker
- **THEN** the schema is rejected at compile time

### Requirement: Root end from a marker
Without a usable `length`, a top-level `size::implicit` field SHALL take its end from the terminal `stop`, or from the terminal `delimiter` if there is no `stop`, when the fields before that marker have known wire widths. That suffix is reserved.

#### Scenario: Suffix before the marker
- **GIVEN** a `size::implicit` field, a one-byte field, `stop<0x03>`, and `delimiter<0x0A>`
- **WHEN** the decoder receives `41 42 55 03 0A`
- **THEN** the first field holds `41 42` and the second holds `55`

#### Scenario: Marker too early for the suffix
- **GIVEN** the same frame
- **WHEN** the decoder receives `03 0A`
- **THEN** parsing returns `field::invalid_length`

#### Scenario: Two fields that need one marker
- **WHEN** two `size::implicit` fields precede a `stop` and no `length` covers either
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Length and marker together
- **WHEN** a `length` covers only the first of two `size::implicit` fields before a `stop`
- **THEN** the schema is valid: the first field uses the length and the second uses the marker

### Requirement: Marker search
A marker that supplies an end SHALL end a `bytes`, `value`, or `enumeration` at its first complete occurrence, without backtracking to a later one. In a container it is one of the sequences that may end its elements. When a `length` supplies the end, the marker MUST be checked at its resulting position instead of being searched for.

#### Scenario: Marker byte inside the payload
- **GIVEN** a `size::implicit` field, a one-byte field, `stop<0x03>`, and `delimiter<0x0A>`
- **WHEN** the decoder receives `41 03 42 55 03 0A`
- **THEN** the first `03` ends the region, and parsing returns `field::invalid_delimiter`

#### Scenario: Marker bytes inside a bounded list
- **GIVEN** `length<1, 1, 1, u8>`, a list of zero-terminated elements, and `stop<0>`
- **WHEN** the decoder receives `04 41 00 42 00 00`
- **THEN** the list occupies four bytes, and the last byte is the stop

#### Scenario: Marker byte inside a record
- **GIVEN** a `size::implicit` list of three-byte records and `stop<0>`
- **WHEN** the decoder receives `01 00 02 00`
- **THEN** the list has one record, and the last byte is the stop

### Requirement: Sequences in payload data
Apart from `enumeration` cases, payload bytes SHALL NOT be checked at compile time against terminators, separators, or markers. The schema author must choose sequences that occur only where intended, including matches across the join of a value and its terminator, and inside the fields that are reserved before a marker.

#### Scenario: Match across a join
- **GIVEN** `bytes` terminated by `aba`
- **WHEN** the value `ab` is followed by its terminator, giving `ababa`
- **THEN** the field is empty, because the first terminator starts at offset zero

#### Scenario: Marker in a reserved field
- **GIVEN** a frame of `bytes<size::implicit>`, a four-byte field, and `stop<';'>`
- **WHEN** the decoder receives `ab12;4;`
- **THEN** the first field is empty, the second holds `ab12`, and five bytes are consumed, because the first `;` is the marker

#### Scenario: Separator at the start of a reserved field
- **GIVEN** a frame of a `size::implicit` comma-delimited list of quotable elements, a four-byte field, and `stop<';'>`
- **WHEN** the decoder receives `"a",123;`
- **THEN** parsing returns `decoder::invalid_size`, because the comma announces another element

### Requirement: Separator conflicts
The separator of a container with more than one position SHALL NOT start with a sequence that may end the container, because that end would always win. A container whose end is known, and a `quotable` one, is free of this rule.

#### Scenario: Separator equal to the terminator
- **WHEN** a tuple terminated by `\n` separates two members with `\n`
- **THEN** the schema is rejected at compile time

#### Scenario: Separator contains the own terminator
- **GIVEN** a tuple terminated by `\n` that separates two members with `\r\n`
- **WHEN** the decoder receives `a\r\nb\n`
- **THEN** the members hold `a` and `b`

#### Scenario: Reserved field before the marker
- **GIVEN** a `size::implicit` list separated by `\r\n`, a one-byte field, and `stop<'\n'>`
- **WHEN** the decoder receives `a\r\nbx\n`
- **THEN** the elements are `a` and `b`, and the field holds `x`

#### Scenario: Separator equal to the closing marker
- **WHEN** a list with more than one position is quoted with `|` and separated by `|`
- **THEN** the schema is rejected at compile time

#### Scenario: Same separator at two levels
- **WHEN** a comma-delimited tuple holds a comma-delimited list with the size `size::implicit`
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

### Requirement: Known widths and omission
Known-width checks SHALL take omitted positions and absent fields into account. They compare the smallest and the largest possible content, so a width between them that no combination of elements produces is not detected.

#### Scenario: [compile-check] Omitted members
- **WHEN** a one-byte comma-delimited tuple has two `bytes<size::fixed<8>>` members
- **THEN** the schema is valid, because a single comma omits both members

#### Scenario: [compile-check] Absent members
- **WHEN** a one-byte tuple separated by `->` has a one-byte field and two optional fields
- **THEN** the schema is valid, because the first field alone fills the tuple

#### Scenario: Content below the minimum
- **WHEN** a one-byte tuple separated by `->` has a two-byte field and an optional field
- **THEN** the schema is rejected at compile time, because the content has at least the first field or a separator

#### Scenario: Content beyond the maximum
- **WHEN** a five-byte comma-delimited tuple has two one-byte members
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Unreachable width inside the range
- **WHEN** a three-byte comma-delimited tuple has two `bytes<size::fixed<4>>` members
- **THEN** the schema is accepted, although only one, five, and nine bytes can occur

#### Scenario: [compile-check] Width between the limits
- **WHEN** a three-byte implicit list has one or two elements of two bytes
- **THEN** the schema is valid, although every frame returns `decoder::invalid_size`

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
- **WHEN** the decoder receives the message `02 03 41` followed by `03`
- **THEN** the message holds `03 41`, because the stop is checked after it and not searched for

#### Scenario: Message that ends at the marker
- **GIVEN** the same frame with a message that is `bytes<size::implicit>`
- **WHEN** the decoder receives the message `41 42` followed by `03`
- **THEN** the message holds `41 42`

#### Scenario: Suffix inside a message
- **GIVEN** a `length` over `contents`, and a message with a `size::implicit` field followed by a one-byte field
- **WHEN** the length is 3 and the message bytes are `41 42 55`
- **THEN** the first field holds `41 42` and the second holds `55`

#### Scenario: Message shorter than the length
- **GIVEN** a `length` over `contents`, and a message with one two-byte field
- **WHEN** the length states three bytes
- **THEN** parsing returns `field::invalid_length`

#### Scenario: Message without a boundary
- **WHEN** a message holds a `size::implicit` field, and the frame has neither a preceding `length` over `contents` nor a terminal marker
- **THEN** the schema is rejected at compile time, even if its other messages are valid

#### Scenario: Message too large for the length
- **WHEN** a one-byte binary `length` covers `contents`, and one message needs at least 256 bytes
- **THEN** the schema is rejected at compile time

#### Scenario: Terminator in a message contains a scanned marker
- **GIVEN** a message before `stop<0xAA, 0x00>` that is a `size::implicit` tuple with one element terminated by `BB AA 00`, and no `length` covers it
- **WHEN** the decoder receives the message `41 BB AA 00` followed by `AA 00`
- **THEN** the element holds `41`

### Requirement: Header fields before contents
`contents` SHALL NOT count as a field of known wire width, even if all its messages have the same width. A `size::implicit` field before `contents` therefore needs a `length` whose range ends before `contents`.

#### Scenario: Open-ended header field
- **WHEN** a `size::implicit` field precedes `contents` and only a `stop` could supply its end
- **THEN** the schema is rejected at compile time

#### Scenario: Header field with its own length
- **GIVEN** a `length` over a `size::implicit` field, a one-byte command, and `contents`, where command 1 selects a one-byte field
- **WHEN** the decoder receives `02 41 42 01 09`
- **THEN** the header field holds `41 42`, and the message value is 9

### Requirement: Matched size
`size::matched` SHALL end a field after the `enumeration` case that matches, without a prefix or terminator of its own. Only `enumeration` accepts it. Its width MUST NOT count as known, even if all cases have the same length.

#### Scenario: Matched field inside a length
- **GIVEN** a `length` over an `enumeration` with the cases `A` and `BCD` under `size::matched` and a `size::implicit` field
- **WHEN** the decoder receives `05 42 43 44 31 32`
- **THEN** the `enumeration` holds the case `BCD`, and the second field holds `31 32`

#### Scenario: Matched field that leaves slot bytes
- **GIVEN** a comma-delimited tuple with a newline terminator that holds an `enumeration` with the case `OK` under `size::matched` and a second member
- **WHEN** the decoder receives `OK1,2\n`
- **THEN** parsing returns `decoder::invalid_separator`

#### Scenario: Matched field after an open-ended one
- **WHEN** a `size::implicit` field precedes an `enumeration` with the cases `A` and `B` under `size::matched` and a `stop`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Other elements
- **WHEN** `bytes`, a `value`, a `tuple`, or a `list` uses `size::matched`
- **THEN** the declaration is rejected

### Requirement: Open and closed elements
An element SHALL be either closed, so that it finds its own end, or open. A `quotable` element is open, and so is a `bytes`, `value`, or `enumeration` with `size::implicit`. A container with `size::implicit` is closed only under `split::implicit`, with a fixed number of closed elements. Every other element is closed. No sequence around a closed element ends it, except where "Containers before reserved fields" in `container-splitting` cuts out a list.

#### Scenario: Records of different lengths
- **GIVEN** a list with a one-byte size prefix, whose elements are implicit tuples with `size::implicit` of a one-byte type and `bytes` with a one-byte prefix
- **WHEN** the decoder receives `07 01 02 61 62 02 01 63`
- **THEN** the records are type 1 with `61 62` and type 2 with `63`

#### Scenario: Field behind a closed container
- **GIVEN** a frame of such a record and a prefixed field
- **WHEN** the decoder receives `01 01 61 02 62 63`
- **THEN** the record holds type 1 with `61`, and the field holds `62 63`

#### Scenario: Container with an open member
- **WHEN** a frame has only an implicit tuple with `size::implicit`, whose last member is `bytes<size::implicit>`
- **THEN** the schema is rejected at compile time

#### Scenario: Delimited container without an end
- **WHEN** a frame has only a comma-delimited tuple with `size::implicit` and two quoted members
- **THEN** the schema is rejected at compile time, because its last position may be omitted

### Requirement: Complete use of known content
The elements of a container with the size `fixed` or `dynamic` SHALL use all of its content. Unused bytes MUST be reported as `decoder::invalid_size`. The framing layer never ignores them or invents padding; only padding defined by a codec or an `enumeration` case is accepted.

#### Scenario: Unused byte
- **GIVEN** a tuple with the size `fixed<2>`, whose only member has a one-byte prefix
- **WHEN** that prefix is zero and one more byte follows
- **THEN** parsing returns `decoder::invalid_size`

### Requirement: Elements of a list without separators
Under `split::implicit`, the elements of a list SHALL be closed, whatever its `MaxNum`, because nothing shows where an open one ends.

#### Scenario: Open element
- **WHEN** an implicit list with `MaxNum` 1 or 2 holds a `size::implicit` element
- **THEN** the schema is rejected at compile time

#### Scenario: At most one open element
- **GIVEN** a comma-delimited list with `MaxNum` 1, a one-byte size prefix, and a `size::implicit` element
- **WHEN** the decoder receives `02 41 42`, and then a prefix of zero
- **THEN** the list has one element that holds `41 42`, and then none

### Requirement: Content of a fixed size
A container with `size::fixed<N>` SHALL be able to hold `N` bytes: `N` MUST NOT be less than its smallest or more than its largest possible content. Under `split::implicit`, all its elements MUST be closed.

#### Scenario: Members that cannot fill the container
- **WHEN** a three-byte implicit tuple has two one-byte members
- **THEN** the schema is rejected at compile time

#### Scenario: Member wider than the container
- **WHEN** a two-byte tuple holds a `size::implicit` tuple with a four-byte member
- **THEN** the schema is rejected at compile time

#### Scenario: Open member of a known content
- **WHEN** an implicit tuple with the size `fixed<6>` holds a `size::implicit` or `quotable` member between two one-byte members
- **THEN** the schema is rejected at compile time

#### Scenario: Open members with separators
- **GIVEN** a frame of a tuple with the size `fixed<8>`, which holds three `size::implicit` decimal numbers separated by `:`, of a `size::implicit` text, and of `stop<'\n'>`
- **WHEN** the decoder receives `12:34:56 ok` and a newline
- **THEN** the numbers are 12, 34, and 56, and the text is ` ok`
