# Spec Delta

## ADDED Requirements

### Requirement: Message IDs
The ID of a `content` SHALL name the message for the application. It MUST NOT add wire bytes or take part in the selection of a message. The IDs of one `contents` MUST have one type and be unique. They are separate from field IDs and from the IDs of other frames.

#### Scenario: ID and key differ
- **GIVEN** a `content` with the ID 7 that is selected by command 1
- **WHEN** the parser receives a frame with command 1
- **THEN** it delivers that message

#### Scenario: Duplicate message ID
- **WHEN** two messages of one frame have the same ID
- **THEN** the schema is rejected at compile time

#### Scenario: Message IDs of different types
- **WHEN** two messages of one frame have the IDs `0` and `1u`
- **THEN** the schema is rejected at compile time

#### Scenario: [compile-check] ID shared with a field or another frame
- **WHEN** a message has the same ID as one of its fields and as a message of another frame
- **THEN** both schemas are valid

## MODIFIED Requirements

### Requirement: Message content
`content<Id, MatchPolicy, Fields...>` SHALL describe one message as a sequence of `field` descriptions in wire order. It adds no wire bytes of its own and MAY have no fields. It MUST NOT hold framing fields. A frame MUST have at least one other member if any of its messages has no fields.

#### Scenario: Message without fields
- **GIVEN** a one-byte command, `contents` with an empty message for command 1, and `stop<3>`
- **WHEN** the parser receives `01 03`
- **THEN** it consumes both bytes and delivers the empty message

#### Scenario: Frame that could be empty
- **WHEN** a frame holds only `contents`, and one of its messages has no fields
- **THEN** the schema is rejected at compile time, because the frame could occupy no bytes

#### Scenario: [compile-check] Framing field in a message
- **WHEN** a `content` holds a `length`
- **THEN** the declaration is rejected

#### Scenario: [compile-check] Message without a match policy
- **WHEN** a `content` has an ID that a `field` follows directly
- **THEN** the declaration is rejected
