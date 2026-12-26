# container-splitting Specification

## Purpose

Defines how the content of a `tuple` or `list` is divided into positions, how the end of a container is found, and how omitted positions and counts are treated.

## Requirements

### Requirement: Order of container parsing
The size policy SHALL decide where a container ends, and the split policy how its positions are divided. A count MUST NOT establish a byte boundary, even when `MinNum == MaxNum`.

#### Scenario: Prefix counts bytes
- **GIVEN** a list of three-byte records with a one-byte size prefix
- **WHEN** the parser receives a prefix of 6 and six bytes
- **THEN** the list has two records

#### Scenario: Count without a boundary
- **WHEN** a root list of one-byte elements uses `to_region_end` and nothing supplies its end
- **THEN** the schema is rejected at compile time

### Requirement: Implicit split
`split::implicit` SHALL place children consecutively, without separators or padding, and each child reports its own wire extent. A tuple parses its members in order and MUST exhaust its content. A list parses positions until its content is exhausted.

#### Scenario: Members in wire order
- **GIVEN** a three-byte tuple of an 8-bit and a little-endian 16-bit value
- **WHEN** the parser receives `07 01 02`
- **THEN** the values are 7 and 513

#### Scenario: Content left after the last member
- **GIVEN** a prefixed tuple with one two-byte member
- **WHEN** the prefix states three bytes
- **THEN** parsing returns `field_invalid_size`

#### Scenario: Incomplete last record
- **GIVEN** a prefixed list of three-byte records
- **WHEN** the prefix states four bytes
- **THEN** parsing returns `field_invalid_size`

### Requirement: Fixed split
`split::fixed<N>` SHALL assign exactly `N` wire bytes to each position, including a child's own prefix or terminator. A tuple with `K` members requires `K * N` content bytes, and a list requires a multiple of `N`. `N` MUST be positive.

#### Scenario: Prefix inside a slot
- **GIVEN** a tuple with two-byte slots whose second member has a one-byte prefix
- **WHEN** the content is `41 42 01 43`
- **THEN** the second member holds `43`

#### Scenario: Incomplete slot
- **GIVEN** a list with two-byte slots
- **WHEN** the content has three bytes
- **THEN** parsing returns `field_invalid_size`

#### Scenario: [compile-check] Child policies that can fill a slot
- **WHEN** an eight-byte slot holds `bytes` with `fixed<8>`, `dynamic<1, u8>`, `terminated<0>`, or `to_region_end`
- **THEN** the schema is valid

### Requirement: Delimited split
`split::delimited<Bytes...>` SHALL separate positions with a nonempty byte sequence. Every element finds its own end first, and then a separator or the end of the container MUST follow. A `to_region_end` element, also a last member, stops at the next separator. In an element that ends by another rule, a separator is content.

#### Scenario: Separated members
- **GIVEN** a comma-delimited tuple with three members and a newline terminator
- **WHEN** the parser receives `12,34,56\n`
- **THEN** the members hold `12`, `34`, and `56`

#### Scenario: Multi-byte separator
- **GIVEN** a list separated by `->`
- **WHEN** the content is `a-b->c`
- **THEN** the elements are `a-b` and `c`

#### Scenario: Separator inside prefixed content
- **GIVEN** a comma-delimited list of elements with a one-byte prefix
- **WHEN** the content is `03 41 2C 42`
- **THEN** the list has one element that holds `41 2C 42`

#### Scenario: Prefixed child in a slot
- **GIVEN** the same list
- **WHEN** the content is `01 41 42`
- **THEN** parsing returns `field_invalid_separator`

#### Scenario: Content shorter than an element
- **GIVEN** a comma-delimited list of two-byte elements with a one-byte size prefix
- **WHEN** the content is `ab,c`
- **THEN** parsing returns `field_invalid_size`

### Requirement: Delimited positions
Empty `delimited` content SHALL have zero positions. Nonempty content has one more position than its unprotected separators.

#### Scenario: Empty content
- **GIVEN** a comma-delimited list with `MinNum` 0
- **WHEN** its content is empty
- **THEN** the list is empty

#### Scenario: Edge separators
- **GIVEN** the same list
- **WHEN** the content is `,a,`
- **THEN** the list has three positions, and only the middle one is present

#### Scenario: Only a separator
- **GIVEN** the same list
- **WHEN** the content is `,`
- **THEN** the list has two omitted positions

#### Scenario: Empty content of a one-member tuple
- **GIVEN** a comma-delimited tuple with one member
- **WHEN** its content is empty
- **THEN** parsing returns `container_invalid_count`

### Requirement: Omitted positions
A position that starts with the separator, or with the end of nonempty content, SHALL be omitted. It counts as a position, its element is cleared recursively, and none of the element's own rules apply, also if it requires an enclosure. Neighboring positions MUST NOT shift.

#### Scenario: Omitted middle member
- **GIVEN** a comma-delimited tuple with three members
- **WHEN** the content is `12,,34`
- **THEN** the first member holds `12`, the second has no value, and the third holds `34`

#### Scenario: Omitted nested list
- **GIVEN** a tuple whose second member is a list with `MinNum` 1
- **WHEN** an earlier frame filled the list and the new content is `a,`
- **THEN** the frame is valid, and the list is empty

#### Scenario: Omitted quoted member
- **GIVEN** a comma-delimited tuple of three quoted members
- **WHEN** the content is `"a",,"b"`
- **THEN** the second member has no value

### Requirement: Enclosed empty positions
A position with an empty enclosure SHALL be present, and its element is parsed normally. Its codec or its cases decide whether they accept an empty interior.

#### Scenario: Present empty element
- **GIVEN** a comma-delimited list of quotable `bytes`
- **WHEN** the content is `"",`
- **THEN** the first position holds an empty span, and the second is omitted

#### Scenario: Fixed element
- **GIVEN** a comma-delimited list of quotable values with a one-byte integer codec
- **WHEN** the content is `a,""`
- **THEN** parsing returns `codec_invalid_size`

### Requirement: Position count
A tuple SHALL have exactly its declared number of positions; missing trailing members are not filled in. A list SHALL satisfy `MinNum <= count <= MaxNum`, including omitted positions. A violation returns `container_invalid_count`.

#### Scenario: Missing tuple member
- **GIVEN** a comma-delimited tuple with three members
- **WHEN** the content is `12,34` or `12,34,56,78`
- **THEN** parsing returns `container_invalid_count`

#### Scenario: List below its minimum
- **GIVEN** a list with `MinNum` 2
- **WHEN** its content holds one record
- **THEN** parsing returns `container_invalid_count`

#### Scenario: List above its maximum
- **GIVEN** a comma-delimited list with `MaxNum` 4
- **WHEN** the content is `a,b,c,d,e`
- **THEN** parsing returns `container_invalid_count`

### Requirement: Ends inside a container
A container SHALL tell its elements which sequences may end them, and each element finds its own end. A `terminated` container passes its terminator. A `to_region_end` container, or a `quotable` one without an enclosure, passes the sequences that may end the container itself. A `fixed`, `dynamic`, or enclosed container has a known end and passes nothing from outside. Under `delimited`, the separator is added. A `to_region_end` element ends at the first of these sequences.

#### Scenario: Separator of an outer container inside an enclosure
- **GIVEN** a list separated by `;` and terminated by a newline, whose elements are `to_region_end` tuples of a name and a quotable value, separated by `=`
- **WHEN** the parser receives `a="x;y";b=1` and a newline
- **THEN** the pairs are `a` with `x;y`, and `b` with `1`

#### Scenario: Terminator inside a prefixed element
- **GIVEN** a list terminated by `00` whose elements have a one-byte prefix
- **WHEN** the parser receives `02 41 00 01 42 00`
- **THEN** the elements hold `41 00` and `42`

#### Scenario: Outer sequence inside a known end
- **GIVEN** a comma-delimited row that holds a prefixed list of `bytes` separated by `;`
- **WHEN** the content of the list is `a,b;c`
- **THEN** the elements of the list are `a,b` and `c`

### Requirement: End of a container
A container SHALL test for its own end before its separator, so of two equal sequences the outer one wins. A list tests for its end before each position. A tuple under `implicit` or `fixed` tests only after its last member, and any other byte there returns `field_invalid_size`. After an element under `delimited`, any other byte returns `field_invalid_separator`. If the region ends where a terminator is due, parsing returns `field_invalid_terminator`.

#### Scenario: Terminator inside a record
- **GIVEN** a list of three-byte records terminated by `00`
- **WHEN** the parser receives `01 00 02 03 04 05 00`
- **THEN** the records are `01 00 02` and `03 04 05`

#### Scenario: Record that starts with the terminator
- **GIVEN** the same list
- **WHEN** the parser receives `00 01 02 00`
- **THEN** the first byte ends the list, which is empty

#### Scenario: Same terminator at two levels
- **GIVEN** a list terminated by `00` whose elements are terminated by `00`
- **WHEN** the parser receives `41 00 42 43 00 00`
- **THEN** the elements hold `41` and `42 43`

#### Scenario: Missing inner separator
- **GIVEN** a list separated by `;` of `to_region_end` tuples with two members separated by `=`
- **WHEN** the content is `a;b=1`
- **THEN** the `;` ends the first tuple, and parsing returns `container_invalid_count`

#### Scenario: Bytes after the last member
- **GIVEN** an implicit tuple of two one-byte members, terminated by a newline
- **WHEN** the parser receives `abc` and a newline
- **THEN** parsing returns `field_invalid_size`

#### Scenario: Terminator missing in a known region
- **GIVEN** a five-byte slot that holds a comma-delimited list terminated by `;`
- **WHEN** the slot is `ab,cd`
- **THEN** parsing returns `field_invalid_terminator`

### Requirement: End behind reserved bytes
If fields of `r` bytes are reserved between a container and a sequence that may end it, the container SHALL end where that sequence stands `r` bytes ahead, whatever these bytes would mean as content. Only an opening marker takes precedence, where the next element starts or directly behind the separator before it. A `length` that supplies the end avoids this test.

#### Scenario: Marker byte inside a record before a reserved field
- **GIVEN** a `to_region_end` list of three-byte records, a one-byte field, and `stop<0>`
- **WHEN** the parser receives `01 00 02 55 00`
- **THEN** the list is empty, the field holds `01`, and two bytes are consumed

#### Scenario: Enclosure that starts later
- **GIVEN** a `to_region_end` comma-delimited list of quotable elements, a four-byte field, and `stop<'\n'>`
- **WHEN** the parser receives `a,"x\ny"1234\n`
- **THEN** the list is empty, the field holds `a,"x`, and five bytes are consumed

#### Scenario: Length instead of a search
- **GIVEN** the same frame behind a `length` over the list and the field
- **WHEN** the parser receives `0B` and the same bytes
- **THEN** the elements are `a` and `x\ny`, and the field holds `1234`
