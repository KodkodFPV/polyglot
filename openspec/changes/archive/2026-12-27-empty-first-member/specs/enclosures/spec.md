# Spec Delta

## MODIFIED Requirements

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
