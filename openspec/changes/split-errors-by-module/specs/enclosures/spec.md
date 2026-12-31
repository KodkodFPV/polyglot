# Spec Delta

## MODIFIED Requirements

### Requirement: Quoted size
`size::quoted<Quotes...>` SHALL require an enclosure: the element starts with an opening marker and ends after the closing one. It finds its own end, so it may stand anywhere. Without an opening marker, parsing returns `decoder::invalid_quote`.

#### Scenario: Field of a frame
- **GIVEN** a frame of a quoted `text` with the marker `"` and `stop<'\n'>`
- **WHEN** the decoder receives `"my home"` and a newline
- **THEN** the text is `my home`

#### Scenario: Missing enclosure
- **GIVEN** the same frame
- **WHEN** the decoder receives `my home` and a newline
- **THEN** parsing returns `decoder::invalid_quote`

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
- **THEN** the first two frames hold `ab` and `cd`, and the last one returns `decoder::invalid_count`, because the marker is tested before each element

### Requirement: Interior of an enclosure
Only the markers SHALL be removed before an element is parsed, and the whole interior is its content. Escapes stay in the content.

#### Scenario: Empty interior
- **GIVEN** quoted `bytes`
- **WHEN** the content is `""`
- **THEN** the field holds an empty span

#### Scenario: Codec with a fixed width
- **GIVEN** a quoted value with a one-byte integer codec
- **WHEN** the interior has two bytes
- **THEN** parsing returns `codec::invalid_size`

#### Scenario: Escapes in bytes
- **GIVEN** quoted `bytes` with the marker `"` and the escape `\`
- **WHEN** the content is `"a\"b"`
- **THEN** the field holds `a\"b`

### Requirement: Incomplete enclosure
Parsing SHALL return `decoder::frame_not_ready` as long as more input could change the opening marker, the closing marker, or an escape. Otherwise the result MUST be decided without more input. A region that is complete has no more input.

#### Scenario: Closing marker has not arrived
- **GIVEN** a frame of one quoted `text` with the escape `\`
- **WHEN** `"a`, `"a\`, and `"a\"` have arrived
- **THEN** each call returns `decoder::frame_not_ready`

#### Scenario: Complete at once
- **GIVEN** the same frame
- **WHEN** `"a"` has arrived
- **THEN** the call delivers the text `a`

#### Scenario: Longer opening marker still possible
- **GIVEN** a frame of one quoted element with the markers `#` and `##`
- **WHEN** only `#` has arrived
- **THEN** parsing returns `decoder::frame_not_ready`

#### Scenario: Closing marker that may be an escape
- **GIVEN** a frame of a quoted `text` whose marker and escape are both `"`, and `stop<'\n'>`
- **WHEN** `"a"` has arrived, and then a newline
- **THEN** the first call returns `decoder::frame_not_ready`, and the second delivers the text `a`

### Requirement: Extent of an enclosure
An enclosed element SHALL take exactly its enclosure, both markers included. What must follow depends on its place, as for every closed element: the next member or field, a separator, the end of the container, or the end of a known content. Where the closing marker of a container is due, other bytes return `decoder::invalid_quote`.

#### Scenario: Bytes after the closing marker
- **GIVEN** a comma-delimited row of quoted members
- **WHEN** the content is `"ab"c,d`
- **THEN** parsing returns `decoder::invalid_separator`

#### Scenario: Enclosure in a known content
- **GIVEN** a tuple with a one-byte prefix, whose only member is quotable with `"`
- **WHEN** the content is `"abc"`, `abcde`, or `"ab"c`
- **THEN** the member is `abc`, then `abcde`, and then parsing returns `decoder::invalid_size`

#### Scenario: Bytes before the closing marker
- **GIVEN** an implicit tuple of two one-byte members in brackets
- **WHEN** the content is `[abc]`
- **THEN** parsing returns `decoder::invalid_quote`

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
An enclosure SHALL hide its bytes from every separator, terminator, and marker around it, at any depth, except in a list that "Containers before reserved fields" in `container-splitting` cuts out first. Only a known end cuts it off: if the region ends before the closing marker, parsing returns `decoder::invalid_quote`. Without a known end, parsing waits for the closing marker, also across later terminators.

#### Scenario: Terminator of the row
- **GIVEN** a comma-delimited row of quotable members, terminated by a newline
- **WHEN** the decoder receives `"a\nb",c\n`
- **THEN** the members hold `a\nb` and `c`

#### Scenario: Enclosure that is never closed
- **GIVEN** the same row
- **WHEN** the decoder receives `"ab,c\n`
- **THEN** parsing returns `decoder::frame_not_ready`

#### Scenario: Stop inside a field
- **GIVEN** a frame of quoted or quotable `bytes` and `stop<'\n'>`
- **WHEN** the decoder receives `"a\nb"\n`
- **THEN** the field holds `a\nb`

#### Scenario: Closing marker outside a known content
- **GIVEN** a tuple with the size `fixed<4>`, whose only member is quoted
- **WHEN** the content is `"abcdef"`
- **THEN** parsing returns `decoder::invalid_quote`
