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
A leaf SHALL return `const std::optional<T>&`: a byte span for `bytes` and the decoded value for `value` and `enumeration`. An omitted leaf has no value.

#### Scenario: Leaf types
- **GIVEN** a frame with `bytes`, a `std::uint8_t` value, and an `int` enum
- **WHEN** each field is read
- **THEN** the results are optional references to a byte span, a `std::uint8_t`, and an `int`

#### Scenario: Omitted leaf
- **GIVEN** a comma-delimited tuple with three members
- **WHEN** the content is `12,,34`
- **THEN** the second member has no value

### Requirement: Container results
A container SHALL return a view object by value that is traversed with the same `get<Id>()`. A list view also offers `size()`, `empty()`, a runtime index, and a compile-time `get<Index>()`. A list index MUST be less than the capacity.

#### Scenario: List access
- **GIVEN** a list view with three records
- **WHEN** a record is read by a runtime index and by the same compile-time index
- **THEN** both select the same record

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

#### Scenario: Data refers to parser storage
- **WHEN** a stored value changes after the view was created
- **THEN** the view and its copies show the new value

#### Scenario: Spans refer to the input
- **WHEN** a `bytes` field is read
- **THEN** its span points to the bytes in the application's input

#### Scenario: Omitted leaf after a present one
- **GIVEN** a message whose tuple held a value in its second member
- **WHEN** the next frame carries the same message and omits that member
- **THEN** the member has no value
