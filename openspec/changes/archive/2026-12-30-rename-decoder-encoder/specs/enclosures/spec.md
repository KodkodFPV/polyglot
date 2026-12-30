# Spec Delta

## MODIFIED Requirements

### Requirement: Quoted size
`size::quoted<Quotes...>` SHALL require an enclosure: the element starts with an opening marker and ends after the closing one. It finds its own end, so it may stand anywhere. Without an opening marker, parsing returns `field_invalid_quote`.

#### Scenario: Field of a frame
- **GIVEN** a frame of a quoted `text` with the marker `"` and `stop<'\n'>`
- **WHEN** the decoder receives `"my home"` and a newline
- **THEN** the text is `my home`

#### Scenario: Missing enclosure
- **GIVEN** the same frame
- **WHEN** the decoder receives `my home` and a newline
- **THEN** parsing returns `field_invalid_quote`

#### Scenario: Members of an implicit tuple
- **GIVEN** an implicit tuple of two quoted members with the escape `\`
- **WHEN** the content is `"ab""cd"`
- **THEN** the members hold `ab` and `cd`

#### Scenario: Members with and without quotes
- **GIVEN** a comma-delimited row of a quoted `text` and a decimal number up to the region end
- **WHEN** the row is `"a,b",42`
- **THEN** the values are `a,b` and 42

### Requirement: Quotable size
`size::quotable<Quotes...>` SHALL accept an element with or without an enclosure. If the element starts with an opening marker, it ends like a `quoted` one, and otherwise like a `size::implicit` one, except that a count never ends a list. It is allowed exactly where an open element is.

#### Scenario: Both forms in one column
- **GIVEN** a comma-delimited row of a quotable `text` and a quotable decimal number
- **WHEN** the row is `home,42` and then `"a,b","42"`
- **THEN** the values are `home` and 42, and then `a,b` and 42

#### Scenario: Field before a stop
- **GIVEN** a frame of a quotable `text` and `stop<'\n'>`
- **WHEN** the decoder receives `home` and then `"home"`, each with a newline
- **THEN** the text is `home` both times

#### Scenario: No independent end
- **WHEN** a frame has a quotable field, and nothing supplies its end
- **THEN** the schema is rejected at compile time

#### Scenario: List with a fixed count
- **GIVEN** an implicit list of exactly two two-byte elements before `stop<';'>`, which is quotable with `[` and `]`
- **WHEN** the decoder receives `abcd;`, `[abcd];`, and `;abc;`
- **THEN** the first two frames hold `ab` and `cd`, and the last one returns `container_invalid_count`, because the marker is tested before each element

### Requirement: Closing marker
Inside an enclosure, a complete `Escape + Escape` or `Escape + Close` of the active quote SHALL be content that is consumed as a whole. Otherwise a complete closing marker closes the enclosure, except inside a closed element of an enclosed container, and any other byte is content. Behind the last member of an implicit tuple, it closes even if it starts such a pair. A `bytes`, `value`, or `enumeration` gives opening markers and other quotes no meaning.

#### Scenario: Escaped marker
- **GIVEN** the marker `##` and the escape `\`
- **WHEN** the content is `##a\####`
- **THEN** the interior is `a\##`

#### Scenario: Escaped escape before the closing marker
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** the content is `"a\\",b`
- **THEN** the interior is `a\\`

#### Scenario: Escaped escape before an escaped marker
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** the content is `"a\\\"b"`
- **THEN** the interior is `a\\\"b`

#### Scenario: Escape equal to the marker
- **GIVEN** a quote whose marker and escape are both `"`
- **WHEN** the content is `"a""b"`
- **THEN** the interior is `a""b`

#### Scenario: Neighbouring enclosures with a doubled marker
- **GIVEN** an implicit list of elements with that quote
- **WHEN** the content is `"ab""cd"`
- **THEN** the list has one element, `ab""cd`, because only a separator could divide them

#### Scenario: Another quote inside an enclosure
- **GIVEN** the markers `"` and `'`
- **WHEN** the content is `"a',b",c`
- **THEN** the interior is `a',b`

#### Scenario: Opening marker inside an enclosure
- **GIVEN** the opening marker `[`, the closing marker `]`, and the escape `\`
- **WHEN** the content is `[a[b\]c],d`
- **THEN** the interior is `a[b\]c`

#### Scenario: Binary markers
- **GIVEN** the marker `AA 55` and the escape `7D 7E`
- **WHEN** an element is `AA 55 0D 0A 7D 7E AA 55 01 AA 55`
- **THEN** its interior is `0D 0A 7D 7E AA 55 01`

#### Scenario: Closing marker inside an inner enclosure
- **GIVEN** a comma-delimited tuple in `(` and `)` of a decimal number and a text in double quotes
- **WHEN** the content is `(2,"a)b")`
- **THEN** the members hold 2 and `a)b`

#### Scenario: Doubled marker behind the last member
- **GIVEN** a frame of an implicit tuple of two one-byte members and of `bytes`, both quoted with a quote whose marker and escape are `"`
- **WHEN** the decoder receives `"ab""cd"` and another field follows
- **THEN** the members hold `a` and `b`, and the bytes are `cd`

#### Scenario: Closing marker inside a record
- **GIVEN** an implicit list of three-byte records in brackets
- **WHEN** the content is `[a]bcde]`
- **THEN** the records are `a]b` and `cde`

### Requirement: Opening markers and sequences around them
If a separator or an end is tested where an element starts, neither it nor an opening marker of this element SHALL start with the other, because the two could not be told apart. The sequences that may end a `quotable` container are not compared, because its enclosed form ends in another way.

#### Scenario: Marker equal to the separator
- **WHEN** a member of a comma-delimited tuple has the opening marker `,`
- **THEN** the schema is rejected at compile time

#### Scenario: Marker equal to the end of a list
- **WHEN** an implicit list of quoted elements with the opening marker `"` is terminated by `"`
- **THEN** the schema is rejected at compile time

#### Scenario: Marker that starts with the end of a list
- **WHEN** an implicit list of elements quoted with `<<` and `>` is terminated by `<`
- **THEN** the schema is rejected at compile time

#### Scenario: Quotes of a quotable container
- **GIVEN** a comma-delimited list before `stop<';'>`, which is quotable with `"`, as its elements are
- **WHEN** the decoder receives `a,"b";`
- **THEN** the elements are `a` and `b`

### Requirement: Start of an enclosure
The longest matching opening marker at the start of an element SHALL open the enclosure, also before reserved fields. A marker later in an element without an enclosure is ordinary content.

#### Scenario: Longest marker
- **GIVEN** a comma-delimited row whose members are quotable with `#` and `##`
- **WHEN** the content is `##a,b##,c`
- **THEN** the members are `a,b` and `c`

#### Scenario: Enclosure before reserved bytes
- **GIVEN** a `size::implicit` comma-delimited list of quoted elements, a two-byte field, and `stop<'\n'>`
- **WHEN** the decoder receives `"a\nb"XY\n`, `"q","\nb"XY\n`, or `,"\nb"XY\n`
- **THEN** the elements are `a\nb`, then `q` and `\nb`, then an omitted one and `\nb`

#### Scenario: Enclosure of a first member
- **GIVEN** the same frame with a list separated by `;` of pairs separated by `=`, whose first member is quoted
- **WHEN** the decoder receives `"a\nb"=1;"\nd"=2XY\n`
- **THEN** the pairs are `a\nb` with `1`, and `\nd` with `2`

#### Scenario: Full list before reserved bytes
- **GIVEN** a `size::implicit` implicit list of at most two quoted elements, a one-byte field, and `stop<'\n'>`
- **WHEN** the decoder receives `"a""b""` and a newline
- **THEN** the elements are `a` and `b`, and the field holds `"`

#### Scenario: Marker behind a list of one element
- **GIVEN** a comma-delimited list of at most one quoted element, terminated by `,`, and a quoted field
- **WHEN** the decoder receives `"a","b"`
- **THEN** the list holds `a`, and the field holds `b`

#### Scenario: Marker inside an element
- **GIVEN** a comma-delimited list whose elements are quotable with `"`
- **WHEN** the content is `a"b,c`
- **THEN** the elements are `a"b` and `c`

#### Scenario: Different markers
- **GIVEN** a comma-delimited list whose elements are quotable with `[` and `]`
- **WHEN** the content is `[a,b],c`
- **THEN** the elements are `a,b` and `c`

### Requirement: Extent of an enclosure
An enclosed element SHALL take exactly its enclosure, both markers included. What must follow depends on its place, as for every closed element: the next member or field, a separator, the end of the container, or the end of a known content. Where the closing marker of a container is due, other bytes return `field_invalid_quote`.

#### Scenario: Bytes after the closing marker
- **GIVEN** a comma-delimited row of quoted members
- **WHEN** the content is `"ab"c,d`
- **THEN** parsing returns `field_invalid_separator`

#### Scenario: Enclosure in a known content
- **GIVEN** a tuple with a one-byte prefix, whose only member is quotable with `"`
- **WHEN** the content is `"abc"`, `abcde`, or `"ab"c`
- **THEN** the member is `abc`, then `abcde`, and then parsing returns `field_invalid_size`

#### Scenario: Bytes before the closing marker
- **GIVEN** an implicit tuple of two one-byte members in brackets
- **WHEN** the content is `[abc]`
- **THEN** parsing returns `field_invalid_quote`

#### Scenario: Markers of different widths
- **GIVEN** a tuple with the size `fixed<6>`, whose only member is quoted with the opening marker `<<` and the closing marker `>`
- **WHEN** the content is `<<abc>`
- **THEN** the member is `abc`

#### Scenario: Markers in the size prefix
- **GIVEN** an implicit list with a one-byte prefix and quoted elements
- **WHEN** the decoder receives `05 22 61 62 63 22`
- **THEN** the element holds `61 62 63`

#### Scenario: Member of known width after a quotable one
- **GIVEN** a tuple of a quotable member and a two-byte member, terminated by a newline
- **WHEN** the decoder receives `"ab"cd` and then `abcd`, each with a newline
- **THEN** the members hold `ab` and `cd` both times

### Requirement: Enclosures and sequences around them
An enclosure SHALL hide its bytes from every separator, terminator, and marker around it, at any depth, except in a list that "Containers before reserved fields" in `container-splitting` cuts out first. Only a known end cuts it off: if the region ends before the closing marker, parsing returns `field_invalid_quote`. Without a known end, parsing waits for the closing marker, also across later terminators.

#### Scenario: Terminator of the row
- **GIVEN** a comma-delimited row of quotable members, terminated by a newline
- **WHEN** the decoder receives `"a\nb",c\n`
- **THEN** the members hold `a\nb` and `c`

#### Scenario: Enclosure that is never closed
- **GIVEN** the same row
- **WHEN** the decoder receives `"ab,c\n`
- **THEN** parsing returns `frame_not_ready`

#### Scenario: Stop inside a field
- **GIVEN** a frame of quoted or quotable `bytes` and `stop<'\n'>`
- **WHEN** the decoder receives `"a\nb"\n`
- **THEN** the field holds `a\nb`

#### Scenario: Closing marker outside a known content
- **GIVEN** a tuple with the size `fixed<4>`, whose only member is quoted
- **WHEN** the content is `"abcdef"`
- **THEN** parsing returns `field_invalid_quote`
