# Spec Delta

## MODIFIED Requirements

### Requirement: Enclosure declarations
A `quoted` split SHALL declare at least one quote. Its markers MUST be nonempty, distinct from each other, and different from the separator. A marker MUST NOT start with its doubled escape, because it would be read as content and could never close the enclosure.

#### Scenario: Empty marker
- **WHEN** a quote has an empty marker
- **THEN** the declaration is rejected at compile time

#### Scenario: Repeated marker
- **WHEN** two quotes use the same marker with different escapes
- **THEN** the declaration is rejected at compile time

#### Scenario: Marker equal to the separator
- **WHEN** a marker equals the separator of the base split
- **THEN** the declaration is rejected at compile time

#### Scenario: Marker that starts with the doubled escape
- **WHEN** a quote has the marker `##` and the escape `#`
- **THEN** the declaration is rejected at compile time

#### Scenario: [compile-check] Escape equal to the marker
- **WHEN** a quote has the marker `"` and the escape `"`
- **THEN** the declaration is valid

### Requirement: Closing an enclosure
Inside an enclosure, a complete `Escape + Escape` or `Escape + Marker` of the active quote SHALL be content that is consumed as a whole. Otherwise a complete marker of the active quote closes the enclosure, and any other byte is content. Other quotes have no meaning there.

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

## REMOVED Requirements

### Requirement: No escape for the escape
**Reason**: Text that ends with the escape could not be enclosed, and formats that double the escape could not be parsed.
**Migration**: None. "Closing an enclosure" now describes the doubled escape.
