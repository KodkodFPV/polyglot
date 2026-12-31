# Spec Delta

## MODIFIED Requirements

### Requirement: Call of fill
`fill` SHALL return the frame or an error, and the callback SHALL return this result, also for a frame and message without fields to give. It MAY return an error of its own instead. A callback that returns neither MUST NOT compile. The function of a list MUST NOT call `fill`.

#### Scenario: Callback without fill
- **WHEN** the callback returns nothing, with or without a call of `fill`
- **THEN** compilation fails

#### Scenario: Error of the callback
- **WHEN** the callback returns an error of the application without calling `fill`
- **THEN** `process()` returns it with its number, text, and context, and the output is unchanged

#### Scenario: Message without fields to give
- **GIVEN** a one-byte command, an empty message for command 1, and `stop<3>`
- **WHEN** the callback calls `fill()`
- **THEN** the frame is `01 03`

### Requirement: Accepted values
A `bytes`, `value`, or `enumeration` SHALL accept anything that converts to its value type without narrowing; for `bytes`, this type is `std::span<const std::uint8_t>`. An integer or character of another type is accepted as well, by its number, and one that the value type cannot hold returns `encoder::value_out_of_range`.

#### Scenario: Integer literal
- **GIVEN** a decimal `value` of the type `std::uint16_t`
- **WHEN** the `int` 42 is given
- **THEN** the element is `42`

#### Scenario: Integer that does not fit
- **GIVEN** the same field
- **WHEN** the `int` 70000 or -1 is given
- **THEN** the call returns `encoder::value_out_of_range`

#### Scenario: Character for a number
- **GIVEN** a one-byte binary `value` of the type `std::uint8_t`
- **WHEN** the `char` `#` is given
- **THEN** the element is `23`, whether `char` is signed or not

#### Scenario: Sources of a text
- **WHEN** a `text` gets a string literal, a `std::string`, and a `std::string_view` with the same characters
- **THEN** the three frames are equal

#### Scenario: Narrowing floating-point value
- **WHEN** a `value` of the type `float` gets a `double`
- **THEN** compilation fails

### Requirement: Number of appended elements
A list SHALL have at least `MinNum` and at most `MaxNum` elements, including omitted ones. Otherwise `process()` returns `encoder::invalid_count`. Elements beyond `MaxNum` are not written.

#### Scenario: Too few elements
- **GIVEN** a list with `MinNum` 2
- **WHEN** one element is appended
- **THEN** the call returns `encoder::invalid_count`

#### Scenario: Too many elements
- **GIVEN** a list with `MaxNum` 8
- **WHEN** it gets nine elements, from a range or from a function
- **THEN** the call returns `encoder::invalid_count`

### Requirement: Omitted values
Under `split::delimited`, `std::nullopt` or an empty `std::optional` SHALL omit a member or an element, whatever its kind. Its position holds no bytes, also no markers, but it counts, except where "Omitted optional fields" leaves it out. A `std::optional` with a value gives that value. If the only position of a container is omitted, `process()` returns `encoder::invalid_count`, because empty content has no positions. Anywhere else, neither of them MUST compile.

#### Scenario: Omitted member
- **GIVEN** a comma-delimited tuple of three numbers
- **WHEN** 12, `std::nullopt`, and 34 are given
- **THEN** the content is `12,,34`

#### Scenario: Optional value
- **GIVEN** the same tuple
- **WHEN** the second value is a `std::optional` that holds 5, and then an empty one
- **THEN** the contents are `12,5,34` and `12,,34`

#### Scenario: Omitted element
- **WHEN** a comma-delimited list gets 1, `std::nullopt`, and 3
- **THEN** the content is `1,,3`

#### Scenario: Omitted container
- **GIVEN** a comma-delimited tuple whose second member is a list in brackets
- **WHEN** 1, `std::nullopt`, and 2 are given
- **THEN** the content is `1,,2`

#### Scenario: Only position omitted
- **GIVEN** a comma-delimited tuple with one member, and a comma-delimited list with `MinNum` 0
- **WHEN** the member is omitted, or `std::nullopt` is the only appended element
- **THEN** the calls return `encoder::invalid_count`

#### Scenario: Position that cannot be omitted
- **WHEN** a member of an implicit tuple, or a field of the frame, gets `std::nullopt`
- **THEN** compilation fails
