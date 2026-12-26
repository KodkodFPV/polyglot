# Spec Delta

## ADDED Requirements

### Requirement: Text results
A `text`, which is a `value` of type `std::string_view`, SHALL be read with `get<Id>(output)`, or with `get(index, output)` from a list. The call writes the text without markers, escapes, and padding to memory of the application and returns a `std::string_view` of it. Reading a text without an output MUST NOT compile. Raw bytes without a copy are available as `bytes`.

#### Scenario: Escaped marker and escape
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** `"C:\\\"x\"\\"` is received
- **THEN** the text is `C:\"x"\`

#### Scenario: Output that cannot hold the text
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** `"a\"b"` is read into three and into two bytes
- **THEN** the first result is `a"b`, and the second is `codec_value_out_of_range`

#### Scenario: Omitted text
- **WHEN** an omitted position is read
- **THEN** the result is `field_omitted`

#### Scenario: Text of a message
- **GIVEN** a frame with a text and a message with another text
- **WHEN** the callback reads both by their IDs
- **THEN** it gets both texts through the same frame data

#### Scenario: [compile-check] Other elements
- **WHEN** a number, `bytes`, or a container is read
- **THEN** it compiles only without an output

### Requirement: Escapes in a text
The innermost enclosure around a text SHALL decide its escapes, whether it encloses the text or a container that holds it. `Escape + Escape` becomes the escape and `Escape + Close` the closing marker, from left to right; any other byte stands for itself. A text without an enclosure is copied as it is.

#### Scenario: Escape equal to the marker
- **GIVEN** a quote whose marker and escape are both `"`
- **WHEN** `"a""b"` is received
- **THEN** the text is `a"b`

#### Scenario: Escape before another character
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** `"a\n"` is received, where `\` and `n` are two characters
- **THEN** the text holds both of them

#### Scenario: Different markers
- **GIVEN** the opening marker `[`, the closing marker `]`, and the escape `\`
- **WHEN** `[a[b\]c]` is received
- **THEN** the text is `a[b]c`

#### Scenario: Several quotes
- **GIVEN** the marker `"` with the escape `\`, and the marker `'` with the escape `!`
- **WHEN** `'it!'s\"'` is received
- **THEN** the text is `it's\"`

#### Scenario: Text without an enclosure
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** `"a\\b"` is received in one frame and `a\\b` in the next
- **THEN** the texts are `a\b` and `a\\b`

#### Scenario: List inside an enclosure
- **GIVEN** a comma-delimited row that holds a quoted comma-delimited list of `text`
- **WHEN** the list is received as `"a\"b,c"`
- **THEN** its elements are `a"b` and `c`

## MODIFIED Requirements

### Requirement: Leaf results
A leaf SHALL return `const std::optional<T>&`: a byte span for `bytes` and the decoded value for `value` and `enumeration`. An omitted leaf has no value. "Text results" describes the only exception.

#### Scenario: Leaf types
- **GIVEN** a frame with `bytes`, a `std::uint8_t` value, and an `int` enum
- **WHEN** each field is read
- **THEN** the results are optional references to a byte span, a `std::uint8_t`, and an `int`

#### Scenario: Omitted leaf
- **GIVEN** a comma-delimited tuple with three members
- **WHEN** the content is `12,,34`
- **THEN** the second member has no value
