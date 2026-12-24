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
- **WHEN** a frame's only field is `Bytes<size::ToRegionEnd>`
- **THEN** the schema is rejected at compile time

### Requirement: Wire extent and content
A field's wire extent SHALL include its own size prefix or terminator, and its content SHALL exclude them. Container content includes complete child representations, separators, enclosure markers, and escape bytes.

#### Scenario: Prefix outside the content
- **GIVEN** a list with a one-byte size prefix and double-quote enclosures
- **WHEN** the parser receives `05 22 61 62 63 22`
- **THEN** the content is the five bytes after the prefix, and the wire extent is six bytes

### Requirement: Fixed size
`size::Fixed<N>` SHALL occupy exactly `N` content bytes. `N` MUST be positive.

#### Scenario: Fixed content
- **GIVEN** `Bytes<size::Fixed<2>>`
- **WHEN** the parser reaches `41 42 43`
- **THEN** the field holds `41 42`

#### Scenario: [compile-check] Zero width
- **WHEN** a schema uses `size::Fixed<0>`
- **THEN** the declaration is rejected

### Requirement: Dynamic size
`size::Dynamic<N, Codec>` SHALL read `N` prefix bytes that state the number of content bytes after them. The count excludes the prefix itself. `N` MUST be positive and accepted by the codec, and the codec's type MUST be unsigned.

#### Scenario: Prefix and content
- **GIVEN** `Bytes<size::Dynamic<1, U8>>`
- **WHEN** the parser reaches `02 41 42`
- **THEN** the field holds `41 42` and occupies three wire bytes

#### Scenario: Prefix that cannot be decoded
- **GIVEN** a one-character decimal prefix
- **WHEN** the prefix byte is `x`
- **THEN** parsing returns `FieldInvalidLength`

#### Scenario: Size beyond the address range
- **GIVEN** an eight-byte prefix
- **WHEN** all its bytes are `FF`
- **THEN** parsing returns `FieldInvalidLength`

#### Scenario: Signed prefix codec
- **WHEN** the prefix codec decodes a signed type
- **THEN** the declaration is rejected at compile time

### Requirement: Terminated size
`size::Terminated<Bytes...>` SHALL end content at the first complete occurrence of its sequence, even where a nested element or enclosure would read those bytes differently. The field consumes the terminator, which MUST NOT be empty.

#### Scenario: First occurrence
- **GIVEN** `Bytes<size::Terminated<','>>` followed by a `Delimiter<','>`
- **WHEN** the parser receives `A,,B,`
- **THEN** the field holds `A`, the second comma is the delimiter, and the frame occupies three bytes

#### Scenario: [compile-check] Empty terminator
- **WHEN** a schema uses `size::Terminated<>`
- **THEN** the declaration is rejected

### Requirement: Content up to the region end
`size::ToRegionEnd` SHALL consume everything up to the end assigned by the parent, without a prefix or terminator of its own. The schema MUST establish that end independently of the field.

#### Scenario: End from a marker
- **GIVEN** `Bytes<size::ToRegionEnd>` followed by `Stop<'!'>`
- **WHEN** the parser reaches `00 81 21`
- **THEN** the field holds `00 81`

### Requirement: Empty content
Every size policy except `size::Fixed` SHALL permit empty content. `Bytes` then holds an empty span, and a `Value` codec MUST accept the empty representation. A valid frame still occupies at least one wire byte.

#### Scenario: Empty bytes
- **GIVEN** `Bytes` fields with a dynamic, a terminated, and a `ToRegionEnd` size, followed by `Stop<'!'>`
- **WHEN** the parser receives `00 2C 21`
- **THEN** all three fields hold an empty span

#### Scenario: Codec that rejects empty input
- **GIVEN** a `Value` with a one-byte integer codec and a dynamic size
- **WHEN** the prefix is zero
- **THEN** parsing returns `CodecInvalidSize`

### Requirement: Complete use of a slot
A child that receives an exact slot SHALL consume all of it. Unused bytes MUST be reported as `FieldInvalidSize`. The framing layer never ignores them or invents padding; only padding defined by a codec or an `Enum` case is accepted.

#### Scenario: Unused slot byte
- **GIVEN** two-byte slots, the second of which holds a field with a one-byte prefix
- **WHEN** that prefix is zero and one more byte fills the slot
- **THEN** parsing returns `FieldInvalidSize`

### Requirement: ToRegionEnd in slots
Any number of siblings SHALL be allowed to use `ToRegionEnd` under `split::Fixed` and `split::Delimited`, because every child has its own slot. The interior of an enclosed element is such a slot too.

#### Scenario: Several open-ended members
- **GIVEN** a comma-delimited tuple with three `ToRegionEnd` members and a newline terminator
- **WHEN** the parser receives `12,34,56\n`
- **THEN** the members hold `12`, `34`, and `56`

### Requirement: ToRegionEnd in implicit tuples
Under `split::Implicit`, a `ToRegionEnd` member SHALL be followed only by members with statically known wire widths. The parent reserves that suffix first. Only `size::Fixed` gives a known width, and no width is known under `Quoted<Implicit>`, because an optional enclosure may add markers.

#### Scenario: Reserved suffix
- **GIVEN** a prefixed tuple with a `ToRegionEnd` member followed by a one-byte member
- **WHEN** the content is `41 42 55`
- **THEN** the first member holds `41 42` and the second holds `55`

#### Scenario: Content shorter than the suffix
- **GIVEN** the same tuple
- **WHEN** the content is empty
- **THEN** parsing returns `FieldInvalidSize`

#### Scenario: Suffix of unknown width
- **WHEN** the member after `ToRegionEnd` has a dynamic size
- **THEN** the schema is rejected at compile time

#### Scenario: Suffix under an enclosure
- **WHEN** a `Quoted<Implicit>` tuple has a `ToRegionEnd` member followed by a one-byte member
- **THEN** the schema is rejected at compile time

### Requirement: ToRegionEnd in implicit lists
Under `split::Implicit`, a list of `ToRegionEnd` elements SHALL have `MaxNum == 1`, since nothing separates its repetitions. Nonempty content becomes one position, and empty content has none.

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

### Requirement: Root end from Length
A top-level `ToRegionEnd` field SHALL take its end from a preceding `Length` whose range contains it, when the fields after it through `To` have known wire widths. That suffix is reserved. A `Length` placed after the field can validate its range but MUST NOT supply its end.

#### Scenario: Suffix inside the range
- **GIVEN** a `Length` over a `ToRegionEnd` field and a one-byte field
- **WHEN** the parser receives `03 41 42 55`
- **THEN** the first field holds `41 42` and the second holds `55`

#### Scenario: Later Length
- **WHEN** the only other field is a `Length` placed after the `ToRegionEnd` field
- **THEN** the schema is rejected at compile time

#### Scenario: Range that excludes the field
- **WHEN** the preceding `Length` covers only itself and there is no marker
- **THEN** the schema is rejected at compile time

### Requirement: Root end from a marker
Without a usable `Length`, a top-level `ToRegionEnd` field SHALL take its end from the terminal `Stop`, or from the terminal `Delimiter` if there is no `Stop`, when the fields before that marker have known wire widths. That suffix is reserved.

#### Scenario: Suffix before the marker
- **GIVEN** a `ToRegionEnd` field, a one-byte field, `Stop<0x03>`, and `Delimiter<0x0A>`
- **WHEN** the parser receives `41 42 55 03 0A`
- **THEN** the first field holds `41 42` and the second holds `55`

#### Scenario: Marker too early for the suffix
- **GIVEN** the same frame
- **WHEN** the parser receives `03 0A`
- **THEN** parsing returns `FieldInvalidLength`

#### Scenario: Two fields that need one marker
- **WHEN** two `ToRegionEnd` fields precede a `Stop` and no `Length` covers either
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Length and marker together
- **WHEN** a `Length` covers only the first of two `ToRegionEnd` fields before a `Stop`
- **THEN** the schema is valid: the first field uses the length and the second uses the marker

### Requirement: Marker search
A marker that supplies an end SHALL be taken at its first complete occurrence, without backtracking to a later one. When a `Length` supplies the end, the marker MUST be checked at its resulting position instead of being searched for.

#### Scenario: Marker byte inside the payload
- **GIVEN** a `ToRegionEnd` field, a one-byte field, `Stop<0x03>`, and `Delimiter<0x0A>`
- **WHEN** the parser receives `41 03 42 55 03 0A`
- **THEN** the first `03` ends the region, and parsing returns `FieldInvalidDelimiter`

#### Scenario: Marker bytes inside a bounded list
- **GIVEN** `Length<1, 1, 1, U8>`, a list of zero-terminated elements, and `Stop<0>`
- **WHEN** the parser receives `04 41 00 42 00 00`
- **THEN** the list occupies four bytes, and the last byte is the stop

### Requirement: Nested terminators
A terminator SHALL NOT contain the complete terminator of an enclosing container, whatever policies lie between them, because the outer scan examines every byte. Sequences conflict only when all bytes of the contained sequence match; a shared prefix is allowed.

#### Scenario: Same terminator
- **WHEN** a container terminated by `AA 00` holds an element terminated by `AA 00`
- **THEN** the schema is rejected at compile time

#### Scenario: Outer terminator inside a longer one
- **WHEN** a container terminated by `AA 00` holds an element terminated by `BB AA 00 CC`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Shared prefix
- **WHEN** a container terminated by `AA BB` holds an element terminated by `AA 00`
- **THEN** the schema is valid

#### Scenario: [compile-check] Shorter nested terminator
- **WHEN** a container terminated by `AA 00` holds an element terminated by `AA`
- **THEN** the schema is valid

### Requirement: Terminators and scanned markers
A terminator SHALL NOT contain a `Stop` or `Delimiter` that is searched for to find the end of its region. A marker checked at an already known position imposes no such restriction.

#### Scenario: Scanned stop
- **WHEN** a `ToRegionEnd` tuple before `Stop<0xAA, 0x00>` holds an element terminated by `BB AA 00`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Stop at a known position
- **WHEN** a `Length` bounds a tuple before `Stop<0xAA, 0x00>` that holds an element terminated by `AA 00`
- **THEN** the schema is valid

### Requirement: Sequences in payload data
Apart from `Enum` cases, payload bytes SHALL NOT be checked at compile time against terminators, separators, or markers. The schema author must choose sequences that occur only where intended, including matches across the join of a value and its terminator.

#### Scenario: Match across a join
- **GIVEN** `Bytes` terminated by `aba`
- **WHEN** the value `ab` is followed by its terminator, giving `ababa`
- **THEN** the field is empty, because the first terminator starts at offset zero

### Requirement: Separator conflicts
The separator of a container with more than one position SHALL NOT contain the container's own terminator, an enclosing container's terminator, or a scanned marker. A terminator or separator nested in a `Delimited` container MUST NOT contain that container's separator.

#### Scenario: Separator contains the own terminator
- **WHEN** a tuple terminated by `\n` separates two members with `\r\n`
- **THEN** the schema is rejected at compile time

#### Scenario: Same separator at two levels
- **WHEN** a comma-delimited tuple holds a comma-delimited list
- **THEN** the schema is rejected at compile time

#### Scenario: Element terminator equals the separator
- **WHEN** a list separated by `\n` repeats elements terminated by `\n`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Single position
- **WHEN** a list with `MaxNum` 1 has the same separator and terminator
- **THEN** the schema is valid, because the separator never occurs

### Requirement: Separators behind an enclosure
`split::Quoted` SHALL lift the restriction on nested separators and terminators for its own container, because an enclosure hides the element. Restrictions from containers further out MUST remain.

#### Scenario: Same separator inside an enclosure
- **GIVEN** a quoted comma-delimited row that holds a comma-delimited list
- **WHEN** the parser receives `@12,"1,2,3",34\n`
- **THEN** the list holds `1`, `2`, and `3`

#### Scenario: Separator of an outer container
- **WHEN** a comma-delimited list holds a quoted tuple that holds a comma-delimited list
- **THEN** the schema is rejected at compile time

### Requirement: Known widths
An element SHALL be able to fill the width that its parents fix: a slot, a fixed-size container, or what fixed siblings leave of it. Nested content, codec widths, and enum cases count.

#### Scenario: Child narrower than its slot
- **WHEN** an eight-byte slot holds `Bytes<size::Fixed<3>>`
- **THEN** the schema is rejected at compile time

#### Scenario: Members that cannot fill the container
- **WHEN** a three-byte implicit tuple has two one-byte members
- **THEN** the schema is rejected at compile time

#### Scenario: Codec that does not accept the slot width
- **WHEN** a two-byte slot holds a `ToRegionEnd` value whose codec accepts one byte
- **THEN** the schema is rejected at compile time

#### Scenario: No enum case of the slot width
- **WHEN** a two-byte slot holds a `ToRegionEnd` enum with cases of one and three bytes
- **THEN** the schema is rejected at compile time

### Requirement: Known widths and omission
Known-width checks SHALL take omitted positions into account. They compare the smallest and the largest possible content, so a width between them that no combination of elements produces is not detected.

#### Scenario: [compile-check] Omitted members
- **WHEN** a one-byte comma-delimited tuple has two `Bytes<size::Fixed<8>>` members
- **THEN** the schema is valid, because a single comma omits both members

#### Scenario: Content beyond the maximum
- **WHEN** a five-byte comma-delimited tuple has two one-byte members
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Unreachable width inside the range
- **WHEN** a three-byte comma-delimited tuple has two `Bytes<size::Fixed<4>>` members
- **THEN** the schema is accepted, although only one, five, and nine bytes can occur

### Requirement: Sizes that a prefix can state
A `Dynamic` prefix and a `Length` SHALL be able to state the smallest size of their content or range.

#### Scenario: Prefix too small
- **WHEN** a one-byte binary prefix precedes content of at least 256 bytes
- **THEN** the schema is rejected at compile time

#### Scenario: Text prefix too small
- **WHEN** a two-digit decimal prefix precedes content of at least 100 bytes
- **THEN** the schema is rejected at compile time

#### Scenario: Length too small
- **WHEN** a one-byte binary `Length` covers a range of at least 256 bytes
- **THEN** the schema is rejected at compile time

### Requirement: Fields inside a message
The fields of a `Content` SHALL follow every boundary rule for top-level fields, as if they stood in the frame in place of `Contents`. The schema MUST be valid for each listed message, and each message MAY get its end in a different way.

#### Scenario: Message that ends itself
- **GIVEN** a frame with `Contents` and `Stop<0x03>`, and a message that is `Bytes` with a one-byte size prefix
- **WHEN** the parser receives the message `02 03 41` followed by `03`
- **THEN** the message holds `03 41`, because the stop is checked after it and not searched for

#### Scenario: Message that ends at the marker
- **GIVEN** the same frame with a message that is `Bytes<size::ToRegionEnd>`
- **WHEN** the parser receives the message `41 42` followed by `03`
- **THEN** the message holds `41 42`

#### Scenario: Suffix inside a message
- **GIVEN** a `Length` over `Contents`, and a message with a `ToRegionEnd` field followed by a one-byte field
- **WHEN** the length is 3 and the message bytes are `41 42 55`
- **THEN** the first field holds `41 42` and the second holds `55`

#### Scenario: Message shorter than the length
- **GIVEN** a `Length` over `Contents`, and a message with one two-byte field
- **WHEN** the length states three bytes
- **THEN** parsing returns `FieldInvalidLength`

#### Scenario: Message without a boundary
- **WHEN** a message holds a `ToRegionEnd` field, and the frame has neither a preceding `Length` over `Contents` nor a terminal marker
- **THEN** the schema is rejected at compile time, even if its other messages are valid

#### Scenario: Message too large for the length
- **WHEN** a one-byte binary `Length` covers `Contents`, and one message needs at least 256 bytes
- **THEN** the schema is rejected at compile time

#### Scenario: Terminator in a message contains a scanned marker
- **WHEN** a message before `Stop<0xAA, 0x00>` is a `ToRegionEnd` tuple with an element terminated by `BB AA 00`, and no `Length` covers it
- **THEN** the schema is rejected at compile time

### Requirement: Header fields before contents
`Contents` SHALL NOT count as a field of known wire width, even if all its messages have the same width. A `ToRegionEnd` field before `Contents` therefore needs a `Length` whose range ends before `Contents`.

#### Scenario: Open-ended header field
- **WHEN** a `ToRegionEnd` field precedes `Contents` and only a `Stop` could supply its end
- **THEN** the schema is rejected at compile time

#### Scenario: Header field with its own length
- **GIVEN** a `Length` over a `ToRegionEnd` field, a one-byte command, and `Contents`, where command 1 selects a one-byte field
- **WHEN** the parser receives `02 41 42 01 09`
- **THEN** the header field holds `41 42`, and the message value is 9

### Requirement: Matched size
`size::Matched` SHALL end a field after the `Enum` case that matches, without a prefix or terminator of its own. Only `Enum` accepts it. Its width MUST NOT count as known, even if all cases have the same length.

#### Scenario: Matched field inside a length
- **GIVEN** a `Length` over an `Enum` with the cases `A` and `BCD` under `size::Matched` and a `ToRegionEnd` field
- **WHEN** the parser receives `05 42 43 44 31 32`
- **THEN** the `Enum` holds the case `BCD`, and the second field holds `31 32`

#### Scenario: Matched field that leaves slot bytes
- **GIVEN** a comma-delimited tuple with a newline terminator that holds an `Enum` with the case `OK` under `size::Matched` and a second member
- **WHEN** the parser receives `OK1,2\n`
- **THEN** parsing returns `FieldInvalidSize`

#### Scenario: Matched field after an open-ended one
- **WHEN** a `ToRegionEnd` field precedes an `Enum` with the cases `A` and `B` under `size::Matched` and a `Stop`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Other elements
- **WHEN** `Bytes`, a `Value`, a `Tuple`, or a `List` uses `size::Matched`
- **THEN** the declaration is rejected
