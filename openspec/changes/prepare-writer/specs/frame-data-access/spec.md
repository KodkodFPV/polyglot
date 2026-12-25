# Spec Delta

## ADDED Requirements

### Requirement: Message ID
The frame data of a frame with `contents` SHALL offer the ID of the delivered message as `id`, which is a constant expression. Frame data without a message, including container views, MUST NOT have it.

#### Scenario: One callback for every message
- **GIVEN** a generic callback that stores `data.id`
- **WHEN** a frame with the first message and then a frame with the second one are parsed
- **THEN** the callback stores the ID of the first message and then that of the second

#### Scenario: Reply to a request
- **GIVEN** an application that keeps the ID of the message it expects
- **WHEN** another message arrives before the expected one
- **THEN** only the second call delivers an `id` equal to the kept one

#### Scenario: [compile-check] Frame without contents
- **WHEN** `id` is read from the data of a frame without `contents`, or from a tuple view
- **THEN** the expression does not compile
