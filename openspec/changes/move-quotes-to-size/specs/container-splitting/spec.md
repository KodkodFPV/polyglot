# Spec Delta

## ADDED Requirements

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

## MODIFIED Requirements

### Requirement: Order of container parsing
The size policy SHALL decide where a container ends, and the split policy how its positions are divided. A count MUST NOT establish a byte boundary, even when `MinNum == MaxNum`.

#### Scenario: Prefix counts bytes
- **GIVEN** a list of three-byte records with a one-byte size prefix
- **WHEN** the parser receives a prefix of 6 and six bytes
- **THEN** the list has two records

#### Scenario: Count without a boundary
- **WHEN** a root list of one-byte elements uses `to_region_end` and nothing supplies its end
- **THEN** the schema is rejected at compile time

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

## REMOVED Requirements

### Requirement: Optional enclosures
**Reason**: An enclosure is now a size policy of the element.
**Migration**: Replace `split::quoted<Split, Quotes...>` with `Split`, and the size of its elements with `size::quoted<Quotes...>`, or with `size::quotable<Quotes...>` where the enclosure is optional. See "Quoted size" and "Quotable size" in `enclosures`.

### Requirement: Enclosure declarations
**Reason**: Moved to `enclosures`.
**Migration**: See "Quote declarations" there.

### Requirement: Opening an enclosure
**Reason**: Moved to `enclosures`.
**Migration**: See "Opening marker" there.

### Requirement: Closing an enclosure
**Reason**: Moved to `enclosures`.
**Migration**: See "Closing marker" there.

### Requirement: Enclosure interior
**Reason**: Moved to `enclosures`.
**Migration**: See "Interior of an enclosure" and "End of an enclosure" there.

### Requirement: Enclosures in implicit content
**Reason**: Moved to `enclosures`.
**Migration**: See "End of an enclosure" there.

### Requirement: Enclosures in delimited content
**Reason**: Moved to `enclosures`.
**Migration**: See "End of an enclosure" there.

### Requirement: Enclosures in fixed slots
**Reason**: Moved to `enclosures` and "Known widths".
**Migration**: See "End of an enclosure" there.

### Requirement: Enclosures and outer boundaries
**Reason**: An enclosure now hides its bytes from every sequence around it.
**Migration**: See the requirement of the same name in `enclosures`.

### Requirement: No escape for the escape
**Reason**: Text that ends with the escape could not be enclosed, and formats that double the escape could not be parsed.
**Migration**: None. "Closing marker" in `enclosures` describes the doubled escape.
