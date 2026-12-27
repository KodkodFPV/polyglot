# enclosures Specification

## Purpose

Defines how one element, a field or a whole container, is enclosed in a pair of markers, how its end is found, and how escapes keep a closing marker inside it.

## Requirements

### Requirement: Quoted size
`size::quoted<Quotes...>` SHALL require an enclosure: the element starts with an opening marker and ends after the closing one. It finds its own end, so it may stand anywhere. Without an opening marker, parsing returns `field_invalid_quote`.

#### Scenario: Field of a frame
- **GIVEN** a frame of a quoted `text` with the marker `"` and `stop<'\n'>`
- **WHEN** the parser receives `"my home"` and a newline
- **THEN** the text is `my home`

#### Scenario: Missing enclosure
- **GIVEN** the same frame
- **WHEN** the parser receives `my home` and a newline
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
`size::quotable<Quotes...>` SHALL accept an element with or without an enclosure. If the element starts with an opening marker, it ends like a `quoted` one, and otherwise like a `to_region_end` one. It is allowed exactly where `to_region_end` is.

#### Scenario: Both forms in one column
- **GIVEN** a comma-delimited row of a quotable `text` and a quotable decimal number
- **WHEN** the row is `home,42` and then `"a,b","42"`
- **THEN** the values are `home` and 42, and then `a,b` and 42

#### Scenario: Field before a stop
- **GIVEN** a frame of a quotable `text` and `stop<'\n'>`
- **WHEN** the parser receives `home` and then `"home"`, each with a newline
- **THEN** the text is `home` both times

#### Scenario: No independent end
- **WHEN** a frame has a quotable field, and nothing supplies its end
- **THEN** the schema is rejected at compile time

### Requirement: Interior of an enclosure
Only the markers SHALL be removed before an element is parsed, and the whole interior is its content. Escapes stay in the content.

#### Scenario: Empty interior
- **GIVEN** quoted `bytes`
- **WHEN** the content is `""`
- **THEN** the field holds an empty span

#### Scenario: Codec with a fixed width
- **GIVEN** a quoted value with a one-byte integer codec
- **WHEN** the interior has two bytes
- **THEN** parsing returns `codec_invalid_size`

#### Scenario: Escapes in bytes
- **GIVEN** quoted `bytes` with the marker `"` and the escape `\`
- **WHEN** the content is `"a\"b"`
- **THEN** the field holds `a\"b`

### Requirement: Quoted containers
A `tuple` or `list` with a `quoted` or `quotable` size SHALL have at most one enclosure, around its whole content. Its elements do not inherit it, and each of them MAY declare its own.

#### Scenario: List in one enclosure
- **GIVEN** a comma-delimited row whose second member is a quoted comma-delimited list
- **WHEN** the row is `12,"1,2,3",34`
- **THEN** the list holds `1`, `2`, and `3`

#### Scenario: Enclosures at two levels
- **GIVEN** a comma-delimited list, quoted with `"`, whose elements are quotable with `'`
- **WHEN** the content is `"'a,b',c"`
- **THEN** the elements are `a,b` and `c`

### Requirement: Quote declarations
`quoted` and `quotable` SHALL declare at least one `quote<Open, Close, Escape>`. The markers are arbitrary nonempty byte sequences that may be equal, and an empty escape disables escaping. The opening markers of one policy MUST be distinct. A closing marker MUST NOT start with its doubled escape, because it could never close the enclosure. A separator or end that is tested for where an element starts MUST NOT start with one of its opening markers, nor an end with the separator and such a marker.

#### Scenario: Empty marker
- **WHEN** a quote has an empty opening or closing marker
- **THEN** the declaration is rejected at compile time

#### Scenario: Repeated marker
- **WHEN** two quotes use the same opening marker with different closing markers or escapes
- **THEN** the declaration is rejected at compile time

#### Scenario: Marker that starts with the doubled escape
- **WHEN** a quote has the marker `##` and the escape `#`
- **THEN** the declaration is rejected at compile time

#### Scenario: Marker equal to the separator
- **WHEN** a member of a comma-delimited tuple has the opening marker `,`
- **THEN** the schema is rejected at compile time

#### Scenario: Marker equal to the end of a list
- **WHEN** an implicit list of quoted elements with the opening marker `"` is terminated by `"`
- **THEN** the schema is rejected at compile time

#### Scenario: Marker of a first member
- **WHEN** an implicit list terminated by `"` holds fixed tuples whose first member is quoted with `"`
- **THEN** the schema is rejected at compile time

#### Scenario: End that starts with a separator and a marker
- **WHEN** a comma-delimited list of elements quoted with `"` is terminated by `,"`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] Escape equal to the marker
- **WHEN** a quote has the marker `"` and the escape `"`
- **THEN** the declaration is valid

### Requirement: Opening marker
The longest matching opening marker at the start of an element SHALL open the enclosure. It is tested before every separator and end, also directly behind a separator, but only where another element may start: not behind the last member of a tuple or in a list that already holds `MaxNum` elements. A container without a prefix or an enclosure of its own starts with the marker of its first member, or one behind an empty case. A marker later in an element without an enclosure is ordinary content.

#### Scenario: Longest marker
- **GIVEN** a comma-delimited row whose members are quotable with `#` and `##`
- **WHEN** the content is `##a,b##,c`
- **THEN** the members are `a,b` and `c`

#### Scenario: Enclosure before reserved bytes
- **GIVEN** a `to_region_end` comma-delimited list of quoted elements, a two-byte field, and `stop<'\n'>`
- **WHEN** the parser receives `"a\nb"XY\n`, `"q","\nb"XY\n`, or `,"\nb"XY\n`
- **THEN** the elements are `a\nb`, then `q` and `\nb`, then an omitted one and `\nb`

#### Scenario: Enclosure of a first member
- **GIVEN** the same frame with a list separated by `;` of pairs separated by `=`, whose first member is quoted
- **WHEN** the parser receives `"a\nb"=1;"\nd"=2XY\n`
- **THEN** the pairs are `a\nb` with `1`, and `\nd` with `2`

#### Scenario: Terminator that starts the marker
- **GIVEN** a frame of an implicit list terminated by `<`, whose elements are quoted with `<<` and `>`
- **WHEN** `<<a><<b><` has arrived, and then a byte other than `<`
- **THEN** the first call returns `frame_not_ready`, and the second delivers `a` and `b`

#### Scenario: Full list before reserved bytes
- **GIVEN** a `to_region_end` implicit list of at most two quoted elements, a one-byte field, and `stop<'\n'>`
- **WHEN** the parser receives `"a""b""` and a newline
- **THEN** the elements are `a` and `b`, and the field holds `"`

#### Scenario: Marker behind a list of one element
- **GIVEN** a comma-delimited list of at most one quoted element, terminated by `,`, and a quoted field
- **WHEN** the parser receives `"a","b"`
- **THEN** the list holds `a`, and the field holds `b`

#### Scenario: Marker inside an element
- **GIVEN** a comma-delimited list whose elements are quotable with `"`
- **WHEN** the content is `a"b,c`
- **THEN** the elements are `a"b` and `c`

#### Scenario: Different markers
- **GIVEN** a comma-delimited list whose elements are quotable with `[` and `]`
- **WHEN** the content is `[a,b],c`
- **THEN** the elements are `a,b` and `c`

### Requirement: Closing marker
Inside an enclosure, a complete `Escape + Escape` or `Escape + Close` of the active quote SHALL be content that is consumed as a whole. Otherwise a complete closing marker closes the enclosure, and any other byte is content. Opening markers and other quotes have no meaning there, so one enclosure does not nest.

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

### Requirement: End of an enclosure
An enclosed element SHALL take exactly its enclosure, both markers included. What must follow depends on its place, as for every element that finds its own end: the next member or field, a separator, the end of the container, or the end of the slot.

#### Scenario: Bytes after the closing marker
- **GIVEN** a comma-delimited row of quoted members
- **WHEN** the content is `"ab"c,d`
- **THEN** parsing returns `field_invalid_separator`

#### Scenario: Enclosure in a slot
- **GIVEN** a five-byte slot that is quotable with `"`
- **WHEN** the slot is `"abc"`, `abcde`, or `"ab"c`
- **THEN** the element is `abc`, then `abcde`, and then parsing returns `field_invalid_size`

#### Scenario: Markers of different widths
- **GIVEN** a quoted six-byte slot with the opening marker `<<` and the closing marker `>`
- **WHEN** the slot is `<<abc>`
- **THEN** the element is `abc`

#### Scenario: Markers in the size prefix
- **GIVEN** an implicit list with a one-byte prefix and quoted elements
- **WHEN** the parser receives `05 22 61 62 63 22`
- **THEN** the element holds `61 62 63`

#### Scenario: Member of known width after a quotable one
- **GIVEN** a tuple of a quotable member and a two-byte member, terminated by a newline
- **WHEN** the parser receives `"ab"cd` and then `abcd`, each with a newline
- **THEN** the members hold `ab` and `cd` both times

### Requirement: Enclosures and outer boundaries
An enclosure SHALL hide its bytes from every separator, terminator, and marker around it, at any depth, except as "End behind reserved bytes" in `container-splitting` states. Only a known end cuts it off: if the region ends before the closing marker, parsing returns `field_invalid_quote`. Without a known end, parsing waits for the closing marker, also across later terminators.

#### Scenario: Terminator of the row
- **GIVEN** a comma-delimited row of quotable members, terminated by a newline
- **WHEN** the parser receives `"a\nb",c\n`
- **THEN** the members hold `a\nb` and `c`

#### Scenario: Enclosure that is never closed
- **GIVEN** the same row
- **WHEN** the parser receives `"ab,c\n`
- **THEN** parsing returns `frame_not_ready`

#### Scenario: Stop inside a field
- **GIVEN** a frame of quoted or quotable `bytes` and `stop<'\n'>`
- **WHEN** the parser receives `"a\nb"\n`
- **THEN** the field holds `a\nb`

#### Scenario: Closing marker outside the slot
- **GIVEN** four-byte slots with quoted elements
- **WHEN** the content is `"abcdef"`
- **THEN** parsing returns `field_invalid_quote`

### Requirement: Incomplete enclosure
Parsing SHALL return `frame_not_ready` as long as more input could change the opening marker, the closing marker, or an escape. Otherwise the result MUST be decided without more input. A region that is complete has no more input.

#### Scenario: Closing marker has not arrived
- **GIVEN** a frame of one quoted `text` with the escape `\`
- **WHEN** `"a`, `"a\`, and `"a\"` have arrived
- **THEN** each call returns `frame_not_ready`

#### Scenario: Complete at once
- **GIVEN** the same frame
- **WHEN** `"a"` has arrived
- **THEN** the call delivers the text `a`

#### Scenario: Longer opening marker still possible
- **GIVEN** a frame of one quoted element with the markers `#` and `##`
- **WHEN** only `#` has arrived
- **THEN** parsing returns `frame_not_ready`

#### Scenario: Closing marker that may be an escape
- **GIVEN** a frame of a quoted `text` whose marker and escape are both `"`, and `stop<'\n'>`
- **WHEN** `"a"` has arrived, and then a newline
- **THEN** the first call returns `frame_not_ready`, and the second delivers the text `a`
