# Spec Delta

## MODIFIED Requirements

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

### Requirement: Complete use of known content
The elements of a container with the size `fixed` or `dynamic` SHALL use all of its content. Unused bytes MUST be reported as `decoder::invalid_size`. The framing layer never ignores them or invents padding; only padding defined by a codec or an `enumeration` case is accepted.

#### Scenario: Unused byte
- **GIVEN** a tuple with the size `fixed<2>`, whose only member has a one-byte prefix
- **WHEN** that prefix is zero and one more byte follows
- **THEN** parsing returns `decoder::invalid_size`
