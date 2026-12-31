# container-splitting Specification

## Purpose

Defines how the content of a `tuple` or `list` is divided into positions, how the end of a container is found, and how omitted positions and counts are treated.

## Requirements

### Requirement: Order of container parsing
The size policy SHALL decide where a container ends, and the split policy how its positions are divided. Only with `size::implicit` and `split::implicit` does the number of elements decide: a tuple ends behind its last member, and a list with `MinNum == MaxNum` behind its last element. A variable count MUST NOT establish an end.

#### Scenario: Prefix counts bytes
- **GIVEN** a list of three-byte records with a one-byte size prefix
- **WHEN** the decoder receives a prefix of 6 and six bytes
- **THEN** the list has two records

#### Scenario: Fixed count
- **GIVEN** a frame of an implicit list of exactly two 16-bit little-endian values with `size::implicit`, and a one-byte field
- **WHEN** the decoder receives `01 00 02 00 09`
- **THEN** the list holds 1 and 2, and the field holds `09`

#### Scenario: Count without a boundary
- **WHEN** a root list of zero to four one-byte elements uses `size::implicit`, and nothing supplies its end
- **THEN** the schema is rejected at compile time

### Requirement: Implicit split
`split::implicit` SHALL place children consecutively, without separators or padding, and each child reports its own wire extent. An implicit tuple or list is one with this policy. A tuple, and a list that ends by its count, parses its elements without a test for an end between them. Any other list parses positions until its end.

#### Scenario: Members in wire order
- **GIVEN** a three-byte tuple of an 8-bit and a little-endian 16-bit value
- **WHEN** the decoder receives `07 01 02`
- **THEN** the values are 7 and 513

#### Scenario: Content left after the last member
- **GIVEN** a prefixed tuple with one two-byte member
- **WHEN** the prefix states three bytes
- **THEN** parsing returns `decoder::invalid_size`

#### Scenario: Incomplete last record
- **GIVEN** a prefixed list of three-byte records
- **WHEN** the prefix states four bytes
- **THEN** parsing returns `decoder::invalid_size`

#### Scenario: Marker byte in a list of a fixed count
- **GIVEN** a frame of an implicit list of exactly two one-byte elements with `size::implicit`, and `stop<0>`
- **WHEN** the decoder receives `00 01 00`
- **THEN** the elements hold `00` and `01`

### Requirement: Delimited split
`split::delimited<Bytes...>` SHALL separate positions with a nonempty byte sequence. Every element finds its own end first, and then a separator or the end of the container MUST follow. A `size::implicit` element, also a last member, stops at the next separator. In an element that ends by another rule, a separator is content.

#### Scenario: Separated members
- **GIVEN** a comma-delimited tuple with three members and a newline terminator
- **WHEN** the decoder receives `12,34,56\n`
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
- **THEN** parsing returns `decoder::invalid_separator`

#### Scenario: Content shorter than an element
- **GIVEN** a comma-delimited list of two-byte elements with a one-byte size prefix
- **WHEN** the content is `ab,c`
- **THEN** parsing returns `decoder::invalid_size`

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
- **THEN** parsing returns `decoder::invalid_count`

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
- **THEN** parsing returns `codec::invalid_size`

### Requirement: Position count
A tuple SHALL have a position for each field without the marker `optional`, and at most one for each of its fields. Fields without the marker are not filled in when they are missing. A list SHALL satisfy `MinNum <= count <= MaxNum`, including omitted positions. A violation returns `decoder::invalid_count`.

#### Scenario: Missing tuple member
- **GIVEN** a comma-delimited tuple with three members
- **WHEN** the content is `12,34` or `12,34,56,78`
- **THEN** parsing returns `decoder::invalid_count`

#### Scenario: Limits of a tuple with optional fields
- **GIVEN** a comma-delimited tuple of two numbers and an optional number
- **WHEN** the content is empty, `1`, or `1,2,3,4`
- **THEN** parsing returns `decoder::invalid_count`

#### Scenario: List below its minimum
- **GIVEN** a list with `MinNum` 2
- **WHEN** its content holds one record
- **THEN** parsing returns `decoder::invalid_count`

#### Scenario: List above its maximum
- **GIVEN** a comma-delimited list with `MaxNum` 4
- **WHEN** the content is `a,b,c,d,e`
- **THEN** parsing returns `decoder::invalid_count`

### Requirement: Ends inside a container
A container SHALL tell its elements which sequences may end them. A `terminated` container passes its terminator, and an enclosed one its closing marker. A `size::implicit` container, or a `quotable` one without an enclosure, passes those that may end the container itself. A `fixed` or `dynamic` container passes nothing from outside. Under `delimited`, the separator is added. An open element ends at the nearest of these sequences. Where two start at the same byte, an end wins over a separator.

#### Scenario: Separator of an outer container inside an enclosure
- **GIVEN** a list separated by `;` and terminated by a newline, whose elements are `size::implicit` tuples of a name and a quotable value, separated by `=`
- **WHEN** the decoder receives `a="x;y";b=1` and a newline
- **THEN** the pairs are `a` with `x;y`, and `b` with `1`

#### Scenario: Terminator inside a prefixed element
- **GIVEN** a list terminated by `00` whose elements have a one-byte prefix
- **WHEN** the decoder receives `02 41 00 01 42 00`
- **THEN** the elements hold `41 00` and `42`

#### Scenario: Outer sequence inside a known end
- **GIVEN** a comma-delimited row that holds a prefixed list of `bytes` separated by `;`
- **WHEN** the content of the list is `a,b;c`
- **THEN** the elements of the list are `a,b` and `c`

### Requirement: End of a container
A container SHALL test for its own end before its separator, so of two equal sequences the outer one wins. A list that does not end by its count tests for its end before each position. Behind an element under `delimited`, a byte that starts neither a separator nor an end returns `decoder::invalid_separator`, unless reserved fields follow. Where a terminator is due, other bytes and the end of the region return `decoder::invalid_terminator`.

#### Scenario: Terminator inside a record
- **GIVEN** a list of three-byte records terminated by `00`
- **WHEN** the decoder receives `01 00 02 03 04 05 00`
- **THEN** the records are `01 00 02` and `03 04 05`

#### Scenario: Record that starts with the terminator
- **GIVEN** the same list
- **WHEN** the decoder receives `00 01 02 00`
- **THEN** the first byte ends the list, which is empty

#### Scenario: Same terminator at two levels
- **GIVEN** a list terminated by `00` whose elements are terminated by `00`
- **WHEN** the decoder receives `41 00 42 43 00 00`
- **THEN** the elements hold `41` and `42 43`

#### Scenario: Missing inner separator
- **GIVEN** a list separated by `;` of `size::implicit` tuples with two members separated by `=`
- **WHEN** the content is `a;b=1`
- **THEN** the `;` ends the first tuple, and parsing returns `decoder::invalid_count`

#### Scenario: Bytes after the last member
- **GIVEN** an implicit tuple of two one-byte members, terminated by a newline
- **WHEN** the decoder receives `abc` and a newline
- **THEN** parsing returns `decoder::invalid_terminator`

#### Scenario: Bytes behind a closed tuple
- **GIVEN** a frame of an implicit tuple of two one-byte members with `size::implicit`, and `stop<'\n'>`
- **WHEN** the decoder receives `abc` and a newline
- **THEN** parsing returns `field::invalid_stop`

#### Scenario: Terminator missing in a known region
- **GIVEN** a tuple with the size `fixed<5>` that holds a comma-delimited list terminated by `;`
- **WHEN** the content is `ab,cd`
- **THEN** parsing returns `decoder::invalid_terminator`

### Requirement: Containers before reserved fields
If fields are reserved behind a `size::implicit` container and a sequence ends its region, a `delimited` container SHALL end behind the first element that no separator follows. An unquoted element ends at the nearest sequence and leaves the bytes that are reserved before it. A list under `split::implicit` with a variable count shows no end, so it is cut out in the same way before its elements are parsed, even if that sequence stands inside one of them.

#### Scenario: Marker in an enclosure
- **GIVEN** a frame of a `size::implicit` comma-delimited list of quotable elements, a four-byte field, and `stop<';'>`
- **WHEN** the decoder receives `a,"x;y"1234;` or `"x;y",a1234;`
- **THEN** the elements are `a` and `x;y`, or `x;y` and `a`, and the field holds `1234`

#### Scenario: Unquoted text before the field
- **GIVEN** the same frame
- **WHEN** the decoder receives `a,b1234;`
- **THEN** the elements are `a` and `b`, and the field holds `1234`

#### Scenario: Records before the field
- **GIVEN** a `size::implicit` implicit list of two-byte records, a two-byte field, and `stop<'\r', '\n'>`
- **WHEN** the decoder receives `0A1B7F\r\n`
- **THEN** the records are `0A` and `1B`, and the field holds `7F`

#### Scenario: Marker byte inside a record
- **GIVEN** a `size::implicit` implicit list of three-byte records, a one-byte field, and `stop<0>`
- **WHEN** the decoder receives `01 00 02 55 00`
- **THEN** the list is empty, the field holds `01`, and two bytes are consumed

#### Scenario: Length instead of a search
- **GIVEN** the same frame behind a `length` over the list and the field
- **WHEN** the decoder receives `04 01 00 02 55 00`
- **THEN** the list has the record `01 00 02`, and the field holds `55`

### Requirement: Empty positions before reserved fields
Where fields are reserved and a sequence ends the region, a position SHALL be omitted if a separator starts there, or if its element is an open `bytes`, `value`, or `enumeration` without quotes that takes no bytes. Every other element is parsed, so one that needs bytes returns its error. A `delimited` list that takes no bytes has no positions. A member of an implicit tuple is no position, so without bytes it is present and empty.

#### Scenario: Omitted last element
- **GIVEN** a frame of a `size::implicit` comma-delimited list of quotable elements, a four-byte field, and `stop<';'>`
- **WHEN** the decoder receives `a,1234;` and then `1234;`
- **THEN** the list has the element `a` and an omitted one, and then no elements

#### Scenario: Element that requires quotes
- **GIVEN** the same frame with quoted elements
- **WHEN** the decoder receives `"a",1234;`
- **THEN** parsing returns `decoder::invalid_quote`

#### Scenario: Empty member of an implicit tuple
- **GIVEN** the same frame, whose elements are implicit tuples of a one-byte field and `bytes`, both without a prefix or terminator
- **WHEN** the decoder receives `A,B1234;`
- **THEN** the tuples hold `A` and `B`, each with an empty span behind it

#### Scenario: Element that needs no bytes
- **GIVEN** the same frame, whose elements are an `enumeration` with the cases `A` and empty under `size::matched`
- **WHEN** the decoder receives `1234;` and then `A,1234;`
- **THEN** the list has no elements, and then the case `A` and the empty one

### Requirement: Absent fields
An `optional` field SHALL be absent if its tuple ends before the position of the field. It then reads like an omitted position: its element is cleared recursively, and none of the element's own rules apply. An optional field whose position exists is parsed like any other, with the same errors.

#### Scenario: Fewer positions than fields
- **GIVEN** a tuple of a number, an optional text, and an optional number, separated by commas and terminated by a newline
- **WHEN** the content is `5,abc,7`, `5,abc`, or `5`
- **THEN** all fields have values, the last one is absent, or the last two are absent

#### Scenario: Omitted optional fields
- **GIVEN** the same tuple
- **WHEN** the content is `5,,7`, `5,abc,`, or `5,`
- **THEN** each empty position is omitted, and in `5,` the last field is absent

#### Scenario: Invalid optional field
- **GIVEN** the same tuple
- **WHEN** the content is `5,abc,x`
- **THEN** parsing returns `codec::invalid_character`

#### Scenario: Field of an earlier frame
- **GIVEN** a comma-delimited tuple of a number, and optional fields with a text, a list, and a tuple
- **WHEN** a frame fills all of them, and the next one has only the number
- **THEN** the text returns `data::omitted`, the list is empty, and the members of the inner tuple have no values

#### Scenario: Absent quoted field
- **GIVEN** a comma-delimited tuple of a number and an optional quoted text
- **WHEN** the content is `5`
- **THEN** the frame is valid, and the text is absent

#### Scenario: Every end of a tuple
- **GIVEN** comma-delimited tuples of a number and an optional number that end by a `stop`, a terminator, quotes, a size prefix, or a `length`
- **WHEN** the content is `5`
- **THEN** the second number is absent, and the whole frame is consumed

#### Scenario: End from a container further out
- **GIVEN** a list separated by `;` and terminated by a newline, whose elements are comma-delimited `size::implicit` tuples of a number and an optional number
- **WHEN** the decoder receives `5;6,7` and a newline
- **THEN** the second number is absent in the first tuple, and 7 in the second

#### Scenario: Input that arrives byte by byte
- **GIVEN** a comma-delimited tuple of a number and an optional number, terminated by `\r\n`
- **WHEN** `5`, `5\r`, and `5\r\n` have arrived
- **THEN** the first two calls return `decoder::frame_not_ready`, and the third delivers the frame

### Requirement: Tuple of optional fields
A tuple with only `optional` fields SHALL accept empty content, and all its fields are then absent.

#### Scenario: Empty content of a known end
- **GIVEN** comma-delimited tuples of two optional numbers, one with a terminator, one with quotes, and one with a one-byte size prefix
- **WHEN** the content is empty
- **THEN** the frames are valid, and both numbers are absent

#### Scenario: Only a separator between optional fields
- **GIVEN** the same tuples
- **WHEN** the content is `,`
- **THEN** both numbers are omitted

### Requirement: Absent fields before reserved fields
Where fields are reserved behind a tuple and a sequence ends the region, an `optional` field SHALL be absent if no separator follows the field before it. The first position is tested by "Empty positions before reserved fields". A tuple with only optional fields therefore has no positions if its first element takes no bytes, and an element that needs bytes returns its error.

#### Scenario: Absent field before a checksum
- **GIVEN** a frame of a `size::implicit` comma-delimited tuple of a text and an optional quotable text, a four-byte field, and `stop<';'>`
- **WHEN** the decoder receives `5,abc1234;`, `5,"x;y"1234;`, or `51234;`
- **THEN** the optional text is `abc`, `x;y`, or absent, and the last field holds `1234`

#### Scenario: No positions before a checksum
- **GIVEN** the same frame, whose texts are both optional and `size::implicit`
- **WHEN** the decoder receives `1234;`
- **THEN** both texts are absent, and the last field holds `1234`

#### Scenario: First optional field that needs no bytes
- **GIVEN** the same frame, whose first field is an optional `enumeration` with the cases `A` and empty under `size::matched`
- **WHEN** the decoder receives `1234;`
- **THEN** the `enumeration` is absent, and does not hold the empty case

#### Scenario: First optional field that requires quotes
- **GIVEN** the same frame, whose texts are both optional and quoted
- **WHEN** the decoder receives `1234;`
- **THEN** parsing returns `decoder::invalid_quote`

#### Scenario: Separator before an optional field that requires quotes
- **GIVEN** the same frame with a `size::implicit` text and an optional quoted text
- **WHEN** the decoder receives `,1234;`
- **THEN** parsing returns `decoder::invalid_quote`
