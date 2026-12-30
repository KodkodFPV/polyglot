# Spec Delta

## MODIFIED Requirements

### Requirement: Lifetime of given values
A value SHALL only have to live until the `fill` or `append` that takes it returns. The result of `set` refers to its value, so it MUST be passed on directly. A stored result that is given by its name does not compile. A value MUST NOT stand in the output, which the encoder overwrites.

#### Scenario: Buffer inside the callback
- **GIVEN** a callback that builds a text in a local array
- **WHEN** it gives this text to `fill` and returns
- **THEN** the frame holds the text

#### Scenario: Buffer reused for each element
- **GIVEN** a function of a list that builds every text in the same array
- **WHEN** it appends two different texts
- **THEN** the frame holds both of them

#### Scenario: Stored result of set
- **WHEN** the callback keeps the result of `set` in a variable and gives this variable to `fill`
- **THEN** compilation fails

### Requirement: Quotes named by the application
`set<Id, Quote>` and `append<Quote>` SHALL name the quotes around an element, which MUST be among those of its size policy. A `quoted` element that is not omitted MUST name them. A `quotable` element without named quotes is written without an enclosure. For a field that the message sets, `set<Id, Quote>()` names them without a value. The encoder never chooses quotes itself. A violation MUST NOT compile.

#### Scenario: Choice between two quotes
- **GIVEN** a quotable text with double quotes and brackets
- **WHEN** `home` is given with double quotes, with brackets, and without quotes
- **THEN** the elements are `"home"`, `[home]`, and `home`

#### Scenario: Quotes of a container
- **GIVEN** a comma-delimited row with a quotable list separated by `|`
- **WHEN** `set` names brackets for the list 1 and 6
- **THEN** the element is `[1|6]`

#### Scenario: Quotes of an element
- **GIVEN** a comma-delimited list of quoted texts
- **WHEN** a function appends `a,b` and `c` with brackets
- **THEN** the content is `[a,b],[c]`

#### Scenario: Quoted element without named quotes
- **WHEN** a `quoted` text gets a value, and `set` names no quotes
- **THEN** compilation fails

#### Scenario: Omitted quoted element
- **GIVEN** a comma-delimited tuple of a quoted text and a number
- **WHEN** the text gets `std::nullopt` without named quotes, and the number is 1
- **THEN** the content is `,1`

#### Scenario: Quotes of a key
- **GIVEN** a `quoted` command in double quotes, and a message for command 7 with a one-byte field
- **WHEN** the callback gives `set<command, double_quote>()` and the field 9
- **THEN** the frame is `22 37 22 09`

#### Scenario: Quotes without a value
- **WHEN** `set<Id, Quote>()` names a field that the message does not set, or the quotes of a `quoted` key are not named
- **THEN** compilation fails

#### Scenario: Quotes that the schema does not list
- **WHEN** `set` names quotes that the size policy does not have, or names quotes for an element with another size policy
- **THEN** compilation fails
