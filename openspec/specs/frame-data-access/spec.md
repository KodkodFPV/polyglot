# frame-data-access Specification

## Purpose

Defines how the callback reads a parsed frame: selection by local ID and index, the form of leaf and container results, and how long they stay valid.

## Requirements

### Requirement: Selection by local ID
`get<Id>()` SHALL select a field in its own `frame` or `tuple` scope. For a frame with `contents`, that scope holds the frame fields and the fields of the selected message. An ID that the scope does not declare MUST NOT compile.

#### Scenario: Path through nested scopes
- **GIVEN** a list of records under `root_id::records` with a member `record_id::signal`
- **WHEN** the callback calls `data.get<root_id::records>()[1].get<record_id::signal>()`
- **THEN** it reads the signal of the second record

#### Scenario: Unknown ID
- **WHEN** `get<99>()` is called on a scope without that ID
- **THEN** the call does not compile

#### Scenario: Header and message
- **GIVEN** a frame with a command field and a message with a value field
- **WHEN** the callback reads both by their IDs from the same frame data
- **THEN** it gets the command and the value

#### Scenario: Field of another message
- **WHEN** the callback for one message asks for an ID that only another message declares
- **THEN** the call does not compile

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

### Requirement: Container results
A container SHALL return a view object by value. A tuple view is read with the same `get<Id>()`. A list view offers `size()`, `empty()`, and `[index]`, but no `get<Id>()`. A list index MUST be less than the capacity.

#### Scenario: List access
- **GIVEN** a list view with three records
- **WHEN** the first and the third record are read by their index
- **THEN** each index selects its own record

#### Scenario: List has no IDs
- **WHEN** `get<1>()` is called on a list view
- **THEN** the call does not compile

#### Scenario: Tuple is not indexable
- **WHEN** a tuple view is indexed or asked for its size
- **THEN** the expression does not compile

### Requirement: Unused list positions
List positions from `size()` through the capacity SHALL be cleared, so reading them is safe.

#### Scenario: Shorter list after a longer one
- **GIVEN** a frame that filled two records
- **WHEN** the next frame holds one record
- **THEN** the leaves of the second position have no value

### Requirement: Lifetime of frame data
`frame_data` SHALL be a view, not a snapshot. The next `process()` call overwrites decoded values, and byte spans are valid only while the input bytes they refer to are. The application MUST copy whatever outlives the callback. For a frame with `contents`, the view itself MUST NOT be used after the next `process()` call, which may store another message.

#### Scenario: Data refers to decoder storage
- **WHEN** a stored value changes after the view was created
- **THEN** the view and its copies show the new value

#### Scenario: Spans refer to the input
- **WHEN** a `bytes` field is read
- **THEN** its span points to the bytes in the application's input

#### Scenario: Omitted leaf after a present one
- **GIVEN** a message whose tuple held a value in its second member
- **WHEN** the next frame carries the same message and omits that member
- **THEN** the member has no value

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
