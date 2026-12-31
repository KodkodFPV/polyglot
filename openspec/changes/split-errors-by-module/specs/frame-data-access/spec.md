# Spec Delta

## MODIFIED Requirements

### Requirement: Text results
A `text`, which is a `value` of type `std::string_view`, SHALL be read with `get<Id>(output)`, or with `get(index, output)` from a list. The call writes the text without markers, escapes, and padding to memory of the application and returns a `std::string_view` of it. Reading a text without an output MUST NOT compile. Raw bytes without a copy are available as `bytes`.

#### Scenario: Escaped marker and escape
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** `"C:\\\"x\"\\"` is received
- **THEN** the text is `C:\"x"\`

#### Scenario: Output that cannot hold the text
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** `"a\"b"` is read into three and into two bytes
- **THEN** the first result is `a"b`, and the second is `data::output_buffer_too_small`

#### Scenario: Omitted text
- **WHEN** an omitted position is read
- **THEN** the result is `data::omitted`

#### Scenario: Text of a message
- **GIVEN** a frame with a text and a message with another text
- **WHEN** the callback reads both by their IDs
- **THEN** it gets both texts through the same frame data

#### Scenario: [compile-check] Other elements
- **WHEN** a number, `bytes`, or a container is read
- **THEN** it compiles only without an output
