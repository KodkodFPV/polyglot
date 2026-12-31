# frame-filling Specification

## Purpose

Defines how the callback of an encoder gives the values of a frame: fields by their ID, nested containers, lists, omitted positions, and the quotes around an element.

## Requirements

### Requirement: All fields in one call
`fill(set<Id>(value)...)` SHALL give every field of the frame, and of the message that is written, in one call and in any order. A missing, repeated, or unknown field MUST NOT compile.

#### Scenario: Fields in another order
- **GIVEN** a comma-delimited tuple of a name and a code
- **WHEN** the callback gives the code before the name
- **THEN** the name stands first in the frame

#### Scenario: Missing field
- **WHEN** the callback gives only one of two fields
- **THEN** compilation fails with a diagnostic that every field must be set exactly once

#### Scenario: Repeated field
- **WHEN** the callback gives the same field twice
- **THEN** compilation fails

#### Scenario: Unknown field
- **WHEN** the callback gives an ID that neither the frame nor the message declares
- **THEN** compilation fails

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

### Requirement: Fields of a tuple
`set<Id>(set<MemberId>(value)...)` SHALL give the members of a `tuple` by the same rules as `fill`: all of them, each once, and in any order. An ID is looked up only in its own tuple.

#### Scenario: Tuple in a tuple
- **GIVEN** a tuple of a `point` with `x` and `y`, and a number
- **WHEN** the callback gives the number first and `y` before `x`
- **THEN** the frame holds `x`, `y`, and the number

#### Scenario: Missing member
- **WHEN** the callback gives `x` without `y`
- **THEN** compilation fails

### Requirement: Sources of a list
A `list` SHALL accept a range, whose items become its elements, or a function that takes a `list_builder<List>&` and appends them. The function is called once. It MAY be any callable of the application, and the frame holds the elements where the list stands in the schema.

#### Scenario: Range of numbers
- **GIVEN** a comma-delimited list of decimal numbers in brackets
- **WHEN** it gets an array of 1, 2, and 3
- **THEN** the element is `[1,2,3]`

#### Scenario: Function with a loop
- **GIVEN** the same list
- **WHEN** it gets a lambda that appends 1, 2, and 3 in a loop
- **THEN** the element is `[1,2,3]`

#### Scenario: Named function
- **GIVEN** a function of the application that takes a `list_builder<List>&`
- **WHEN** it is given by its name
- **THEN** the frame holds the elements that it appends

#### Scenario: Empty list
- **GIVEN** the same list with `MinNum` 0
- **WHEN** it gets an empty range, or a function that appends nothing
- **THEN** the element is `[]`

### Requirement: Appended elements
Each `append` SHALL write one element behind the earlier ones. It takes a value, for a `tuple` the fields as in `set`, and for a `list` a range or a function.

#### Scenario: List of tuples
- **GIVEN** a list of records with a channel and a signal
- **WHEN** a function calls `append(set<signal>(-50), set<channel>(1))`
- **THEN** the record holds the channel 1 and then the signal -50

#### Scenario: List in each element
- **GIVEN** a list separated by `;`, whose elements are comma-delimited tuples of a number and a list in brackets separated by `|`
- **WHEN** the elements 1 with 1 and 6, and 2 without numbers are appended
- **THEN** the content is `1,[1|6];2,[]`

#### Scenario: Incomplete element
- **WHEN** `append` gets only one of the two fields of a record
- **THEN** compilation fails

### Requirement: Elements that need a function
A range SHALL be accepted only if `append` accepts each of its items as it is. Elements that are tuples, or that need named quotes, therefore require a function. An array of characters is not accepted, because a string literal ends with a zero.

#### Scenario: Range of structures
- **WHEN** a list of tuples gets an array of structures of the application
- **THEN** compilation fails

#### Scenario: String literal for a list
- **WHEN** a list of one-byte numbers gets the literal `"abc"`
- **THEN** compilation fails

#### Scenario: Range for quoted elements
- **WHEN** a list of `quoted` texts gets an array of texts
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

### Requirement: Omitted optional fields
An `optional` field that is omitted SHALL get neither a position nor a separator if every field behind it is omitted as well. An omitted field before one that is given keeps its position, and so does a field without the marker. A field with a value counts as given, even if the value takes no bytes. Every field MUST still be given to `set`, with `std::nullopt` or an empty `std::optional` for an omitted one.

#### Scenario: Omitted fields at the end
- **GIVEN** a tuple of a number, an optional text, and an optional number, separated by commas and terminated by a newline
- **WHEN** 5, `abc`, and 7 are given, then `std::nullopt` for the last field, and then for the last two
- **THEN** the frames are `5,abc,7\n`, `5,abc\n`, and `5\n`

#### Scenario: Omitted field before a given one
- **GIVEN** the same tuple
- **WHEN** 5, an empty `std::optional`, and 7 are given
- **THEN** the frame is `5,,7\n`

#### Scenario: Omitted field without the marker
- **GIVEN** a comma-delimited tuple of two numbers and an optional number, terminated by a newline
- **WHEN** only the first number has a value
- **THEN** the frame is `5,\n`

#### Scenario: All fields omitted
- **GIVEN** a comma-delimited tuple of two optional numbers, terminated by a newline
- **WHEN** both are omitted
- **THEN** the frame is a newline, and the decoder reads both as absent

#### Scenario: Optional containers and quotes
- **GIVEN** a comma-delimited tuple of a number, an optional quoted text, and an optional list in brackets separated by `|`, terminated by a newline
- **WHEN** 5, `a,b` in double quotes, and the list 1 and 6 are given, and then only 5
- **THEN** the frames are `5,"a,b",[1|6]\n` and `5\n`

#### Scenario: Same values in both directions
- **GIVEN** a frame of `start`, a `length`, a comma-delimited tuple with two optional fields, a checksum, and `stop`
- **WHEN** it is written with every combination of given and omitted optional fields, and the decoder gets each result
- **THEN** the decoder consumes each frame and delivers the same values and omissions

#### Scenario: Optional field that is not given
- **WHEN** the callback gives a tuple without `set` for one of its optional fields
- **THEN** compilation fails with a diagnostic that every field must be set exactly once

### Requirement: Tuple without bytes
If a tuple has one field without the marker `optional` and at least one with it, and its fields and separators take no bytes, the encoder SHALL write one separator. Empty content has no positions, so the decoder would miss the first field.

#### Scenario: First field omitted
- **GIVEN** a comma-delimited tuple of a number and two optional numbers, terminated by a newline
- **WHEN** all three are omitted
- **THEN** the frame is `,\n`, and the decoder reads all three as omitted

#### Scenario: First field with an empty text
- **GIVEN** a comma-delimited tuple of a `size::implicit` text and an optional number, terminated by a newline
- **WHEN** an empty text is given, and the number is omitted
- **THEN** the frame is `,\n`, which the decoder reads as an omitted text
