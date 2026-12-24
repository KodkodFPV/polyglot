# Spec Delta

## MODIFIED Requirements

### Requirement: Selection by local ID
`get<ID>()` SHALL select a field in its own `Frame` or `Tuple` scope. For a frame with `Contents`, that scope holds the frame fields and the fields of the selected message. An ID that the scope does not declare MUST NOT compile.

#### Scenario: Path through nested scopes
- **GIVEN** a list of records under `RootID::Records` with a member `RecordID::Signal`
- **WHEN** the callback calls `data.get<RootID::Records>()[1].get<RecordID::Signal>()`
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

### Requirement: Lifetime of frame data
`FrameData` SHALL be a view, not a snapshot. The next `process()` call overwrites decoded values, and byte spans are valid only while the input bytes they refer to are. The application MUST copy whatever outlives the callback. For a frame with `Contents`, the view itself MUST NOT be used after the next `process()` call, which may store another message.

#### Scenario: Data refers to parser storage
- **WHEN** a stored value changes after the view was created
- **THEN** the view and its copies show the new value

#### Scenario: Spans refer to the input
- **WHEN** a `Bytes` field is read
- **THEN** its span points to the bytes in the application's input

#### Scenario: Omitted leaf after a present one
- **GIVEN** a message whose tuple held a value in its second member
- **WHEN** the next frame carries the same message and omits that member
- **THEN** the member has no value
