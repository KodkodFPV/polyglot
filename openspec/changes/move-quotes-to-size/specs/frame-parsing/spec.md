# Spec Delta

## MODIFIED Requirements

### Requirement: Complete container content
A container whose end is known before its elements are parsed SHALL be split only after its whole content has arrived. That is a `fixed`, `dynamic`, or enclosed container, and one that a `length` or an outer container of this kind bounds. The elements of any other container are parsed as they arrive: they return `frame_not_ready` while more input could change the result, and their errors appear at once.

#### Scenario: Error in a partial container
- **GIVEN** a prefixed list of enum elements whose only case is `A`
- **WHEN** the prefix states two bytes and only the invalid byte `X` has arrived
- **THEN** parsing returns `frame_not_ready`, and `field_invalid_enum` after the second byte

#### Scenario: Error before the terminator
- **GIVEN** a list of the same one-byte enum elements terminated by a newline
- **WHEN** only the invalid byte `X` has arrived
- **THEN** parsing returns `field_invalid_enum`

#### Scenario: Separator that may become an end
- **GIVEN** a list of `bytes` separated by `\r` and terminated by `\r\n`
- **WHEN** `a\r` has arrived, and then `\n`
- **THEN** the first call returns `frame_not_ready`, and the second delivers one element that holds `a`
