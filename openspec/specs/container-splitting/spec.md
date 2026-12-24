# container-splitting Specification

## Purpose

Defines how the content of a `tuple` or `list` is divided into positions, how enclosures protect element bytes, and how omitted positions and counts are treated.

## Requirements

### Requirement: Order of container parsing
The size policy SHALL establish a container's bytes, the split policy SHALL partition them, and only then are the positions counted. A count MUST NOT establish a byte boundary, even when `MinNum == MaxNum`.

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
`split::delimited<Bytes...>` SHALL separate positions with a nonempty byte sequence. Separators are found before the child is parsed, from left to right and without overlap. A child's prefix or terminator MUST NOT hide a separator.

#### Scenario: Separated members
- **GIVEN** a comma-delimited tuple with three members and a newline terminator
- **WHEN** the parser receives `12,34,56\n`
- **THEN** the members hold `12`, `34`, and `56`

#### Scenario: Multi-byte separator
- **GIVEN** a list separated by `->`
- **WHEN** the content is `a-b->c`
- **THEN** the elements are `a-b` and `c`

#### Scenario: Prefixed child in a slot
- **GIVEN** a comma-delimited list of elements with a one-byte prefix
- **WHEN** a slot contains `01 41 42`
- **THEN** parsing returns `field_invalid_size`, because one byte remains unused

#### Scenario: Separator inside prefixed content
- **GIVEN** the same list
- **WHEN** the content is `03 41 2C 42`
- **THEN** the comma splits the content, and parsing returns `field_invalid_size`

### Requirement: Optional enclosures
`split::quoted<SplitPolicy, Quotes...>` SHALL let each element of a base split be enclosed in a marker pair. `quote<Marker, Escape>` uses one byte sequence to open and close, and an empty escape disables escaping. Markers are arbitrary byte sequences.

#### Scenario: Separator inside an enclosure
- **GIVEN** a comma-delimited row with double-quote enclosures
- **WHEN** the parser receives `@12,"1,2,3",34\n`
- **THEN** the second position is `1,2,3`

#### Scenario: Enclosed and plain elements
- **GIVEN** a quoted implicit tuple of two two-byte members
- **WHEN** the content is `"ab"cd` or `abcd`
- **THEN** the members hold `ab` and `cd` in both cases

#### Scenario: Binary markers
- **GIVEN** the marker `AA 55`, the escape `7D 7E`, and the separator `0D 0A`
- **WHEN** an element is `AA 55 0D 0A 7D 7E AA 55 01 AA 55`
- **THEN** its interior is `0D 0A 7D 7E AA 55 01`

### Requirement: Enclosure declarations
A `quoted` split SHALL declare at least one quote. Its markers MUST be nonempty, distinct from each other, and different from the separator.

#### Scenario: Empty marker
- **WHEN** a quote has an empty marker
- **THEN** the declaration is rejected at compile time

#### Scenario: Repeated marker
- **WHEN** two quotes use the same marker with different escapes
- **THEN** the declaration is rejected at compile time

#### Scenario: Marker equal to the separator
- **WHEN** a marker equals the separator of the base split
- **THEN** the declaration is rejected at compile time

### Requirement: Opening an enclosure
At the start of an element, the longest matching marker SHALL open an enclosure. A marker later in an unquoted element is ordinary content.

#### Scenario: Longest marker
- **GIVEN** the markers `#` and `##`
- **WHEN** the content is `##a,b##,c`
- **THEN** the first position is `a,b` and the second is `c`

#### Scenario: Marker inside an unquoted element
- **GIVEN** a comma-delimited list with double-quote enclosures
- **WHEN** the content is `a"b,c`
- **THEN** the elements are `a"b` and `c`

### Requirement: Closing an enclosure
Inside an enclosure, a complete `Escape + Marker` of the active quote SHALL be content that is consumed as a whole. Otherwise a complete marker of the active quote closes the enclosure, and any other byte is content. Other quotes have no meaning there.

#### Scenario: Escaped marker
- **GIVEN** the marker `##` and the escape `\`
- **WHEN** the content is `##a\####`
- **THEN** the element is `a\##`

#### Scenario: Escape equal to the marker
- **GIVEN** a quote whose marker and escape are both `"`
- **WHEN** the content is `"a""b"`
- **THEN** the element is `a""b`

#### Scenario: Another quote inside an enclosure
- **GIVEN** the markers `"` and `'`
- **WHEN** the content is `"a',b",c`
- **THEN** the elements are `a',b` and `c`

### Requirement: No escape for the escape
The escape sequence itself SHALL have no escape. An escape directly before a marker always escapes that marker.

#### Scenario: Doubled escape before a marker
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** the content is `"a\\"`
- **THEN** the marker is escaped, and parsing returns `field_invalid_quote`

### Requirement: Enclosure interior
Only the outer markers SHALL be removed before the child is parsed, and the child MUST consume the whole interior. Escape bytes stay in the content. Markers count toward the container's content size.

#### Scenario: Markers in the size prefix
- **GIVEN** a quoted list of `to_region_end` elements with a one-byte prefix
- **WHEN** the parser receives `05 22 61 62 63 22`
- **THEN** the element holds `61 62 63`

### Requirement: Enclosures in implicit content
Under `quoted<implicit>`, the next child SHALL start right after the closing marker.

#### Scenario: Enclosed first member
- **GIVEN** a quoted implicit tuple of two two-byte members with a one-byte size prefix
- **WHEN** the parser receives `06 22 61 62 22 63 64`
- **THEN** the members hold `ab` and `cd`

### Requirement: Enclosures in delimited content
Under `quoted<delimited>`, a separator or the container end SHALL follow the closing marker.

#### Scenario: Bytes after the closing marker
- **WHEN** the content is `"ab"c,d`
- **THEN** parsing returns `field_invalid_separator`

### Requirement: Enclosures in fixed slots
Under `quoted<fixed<N>>`, the slot's `N` bytes SHALL include both markers, and the closing marker MUST end the slot. A `fixed<K>` child must fit at least one form: `K == N` unquoted, or `K + 2 * M == N` with a marker of length `M`.

#### Scenario: Enclosed child
- **GIVEN** a five-byte slot that holds `bytes<size::fixed<3>>`
- **WHEN** the slot is `"abc"`
- **THEN** the child holds `abc`

#### Scenario: Closing marker before the slot end
- **GIVEN** a five-byte slot that holds `to_region_end` bytes
- **WHEN** the slot is `"ab"c`
- **THEN** parsing returns `field_invalid_size`

#### Scenario: Closing marker outside the slot
- **GIVEN** four-byte slots
- **WHEN** the content is `"abcdef"`
- **THEN** parsing returns `field_invalid_quote`

#### Scenario: Child that fits neither form
- **WHEN** a five-byte slot with a two-byte marker holds `bytes<size::fixed<2>>`
- **THEN** the schema is rejected at compile time

### Requirement: Enclosures and outer boundaries
An enclosure SHALL NOT hide bytes from an outer boundary.

#### Scenario: Terminator inside quotes
- **GIVEN** a quoted row terminated by a newline
- **WHEN** the parser receives `"ab\n`
- **THEN** the newline ends the row, and parsing returns `field_invalid_quote`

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
An unquoted empty slot SHALL be omitted. It counts as a position, its element is cleared recursively, and none of the element's own rules apply. Neighboring positions MUST NOT shift.

#### Scenario: Omitted middle member
- **GIVEN** a comma-delimited tuple with three members
- **WHEN** the content is `12,,34`
- **THEN** the first member holds `12`, the second has no value, and the third holds `34`

#### Scenario: Omitted nested list
- **GIVEN** a tuple whose second member is a list with `MinNum` 1
- **WHEN** an earlier frame filled the list and the new content is `a,`
- **THEN** the frame is valid, and the list is empty

### Requirement: Enclosed empty positions
An enclosed empty slot SHALL be present, and its element is parsed normally. An empty interior satisfies `to_region_end` but not `fixed<N>`.

#### Scenario: Present empty element
- **GIVEN** a quoted comma-delimited list of `to_region_end` bytes
- **WHEN** the content is `"",`
- **THEN** the first position holds an empty span, and the second is omitted

#### Scenario: Fixed element
- **GIVEN** a quoted comma-delimited list of two-byte elements
- **WHEN** the content is `ab,""`
- **THEN** parsing returns `field_invalid_size`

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
