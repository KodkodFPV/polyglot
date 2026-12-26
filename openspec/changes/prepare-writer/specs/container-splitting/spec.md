# Spec Delta

## MODIFIED Requirements

### Requirement: Optional enclosures
`split::quoted<SplitPolicy, Quotes...>` SHALL let each element of a base split be enclosed in a marker pair. `quote<Open, Close, Escape>` names the opening marker, the closing marker, and the escape. They are arbitrary byte sequences, the two markers may be equal, and an empty escape disables escaping. Where only "the marker" is named, it both opens and closes.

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

#### Scenario: Different markers
- **GIVEN** a comma-delimited list with the opening marker `[`, the closing marker `]`, and the escape `\`
- **WHEN** the content is `[a,b],c`
- **THEN** the elements are `a,b` and `c`

#### Scenario: Markers of different widths
- **GIVEN** a six-byte slot with the opening marker `<<` and the closing marker `>`
- **WHEN** the slot is `<<abc>`
- **THEN** the element is `abc`

### Requirement: Enclosure declarations
A `quoted` split SHALL declare at least one quote. Both markers of a quote MUST be nonempty. The opening markers MUST be distinct from each other and different from the separator. A closing marker MUST NOT start with its doubled escape, because it would be read as content and could never close the enclosure.

#### Scenario: Empty marker
- **WHEN** a quote has an empty opening or closing marker
- **THEN** the declaration is rejected at compile time

#### Scenario: Repeated marker
- **WHEN** two quotes use the same opening marker with different closing markers or escapes
- **THEN** the declaration is rejected at compile time

#### Scenario: Marker equal to the separator
- **WHEN** an opening marker equals the separator of the base split
- **THEN** the declaration is rejected at compile time

#### Scenario: Marker that starts with the doubled escape
- **WHEN** a quote has the marker `##` and the escape `#`
- **THEN** the declaration is rejected at compile time

#### Scenario: [compile-check] Escape equal to the marker
- **WHEN** a quote has the marker `"` and the escape `"`
- **THEN** the declaration is valid

### Requirement: Opening an enclosure
At the start of an element, the longest matching opening marker SHALL open an enclosure. A marker later in an unquoted element is ordinary content.

#### Scenario: Longest marker
- **GIVEN** the markers `#` and `##`
- **WHEN** the content is `##a,b##,c`
- **THEN** the first position is `a,b` and the second is `c`

#### Scenario: Marker inside an unquoted element
- **GIVEN** a comma-delimited list with double-quote enclosures
- **WHEN** the content is `a"b,c`
- **THEN** the elements are `a"b` and `c`

### Requirement: Closing an enclosure
Inside an enclosure, a complete `Escape + Escape` or `Escape + Close` of the active quote SHALL be content that is consumed as a whole. Otherwise a complete closing marker of the active quote closes the enclosure, and any other byte is content. Opening markers and other quotes have no meaning there, so enclosures of one element do not nest.

#### Scenario: Escaped marker
- **GIVEN** the marker `##` and the escape `\`
- **WHEN** the content is `##a\####`
- **THEN** the element is `a\##`

#### Scenario: Escaped escape before the closing marker
- **GIVEN** a comma-delimited list with the marker `"` and the escape `\`
- **WHEN** the content is `"a\\",b`
- **THEN** the elements are `a\\` and `b`

#### Scenario: Escaped escape before an escaped marker
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** the content is `"a\\\"b"`
- **THEN** the element is `a\\\"b`

#### Scenario: Escape equal to the marker
- **GIVEN** a quote whose marker and escape are both `"`
- **WHEN** the content is `"a""b"`
- **THEN** the element is `a""b`

#### Scenario: Another quote inside an enclosure
- **GIVEN** the markers `"` and `'`
- **WHEN** the content is `"a',b",c`
- **THEN** the elements are `a',b` and `c`

#### Scenario: Opening marker inside an enclosure
- **GIVEN** the opening marker `[`, the closing marker `]`, and the escape `\`
- **WHEN** the content is `[a[b\]c],d`
- **THEN** the elements are `a[b\]c` and `d`

### Requirement: Enclosures in fixed slots
Under `quoted<fixed<N>>`, the slot's `N` bytes SHALL include both markers, and the closing marker MUST end the slot. A `fixed<K>` child must fit at least one form: `K == N` unquoted, or `K + O + C == N` with an opening marker of length `O` and a closing marker of length `C`.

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

## REMOVED Requirements

### Requirement: No escape for the escape
**Reason**: Text that ends with the escape could not be enclosed, and formats that double the escape could not be parsed.
**Migration**: None. "Closing an enclosure" now describes the doubled escape.
