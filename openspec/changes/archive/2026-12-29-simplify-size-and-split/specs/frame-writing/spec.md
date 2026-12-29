# Spec Delta

## ADDED Requirements

### Requirement: Written content of a fixed size
The content of a container with the size `fixed<N>` MUST take exactly that width; otherwise `process()` returns `field_invalid_size`. Only an element that has the size `fixed` itself SHALL be filled with zeros.

#### Scenario: Text shorter than its field
- **GIVEN** a list of texts with the size `fixed<4>`
- **WHEN** `ab` and `c` are written
- **THEN** the elements are `61 62 00 00` and `63 00 00 00`

#### Scenario: Integer wider than its field
- **GIVEN** a value with the size `fixed<3>` and a 32-bit `integer_be`
- **WHEN** 258 is written
- **THEN** the element is `00 01 02`

#### Scenario: Prefixed text in a container of a fixed size
- **GIVEN** a tuple with the size `fixed<4>`, whose only member is a text with a one-byte prefix
- **WHEN** `abc` and then `ab` are written
- **THEN** the first content is `03 61 62 63`, and the second call returns `field_invalid_size`

#### Scenario: Container that is not full
- **GIVEN** a list of two-byte records with the size `fixed<6>`
- **WHEN** two records are written
- **THEN** the call returns `field_invalid_size`

## MODIFIED Requirements

### Requirement: Writer construction
`writer(frame, callback)` SHALL take the schema from the type of `frame` and store the callback by value. It MUST accept the same schemas as the parser. Each `process()` calls the callback once with a `frame_builder<Frame>&` and returns its result.

#### Scenario: One schema for both directions
- **GIVEN** a frame with every framing field, a nested tuple, and a list
- **WHEN** it is written, and the parser gets the result
- **THEN** the parser consumes the whole result and delivers the same values

#### Scenario: Schema that the parser rejects
- **WHEN** a writer is declared for a frame whose only field is `bytes<size::implicit>`
- **THEN** the schema is rejected at compile time

#### Scenario: Unsuitable writer callback
- **WHEN** the callback accepts an `int` instead of the builder
- **THEN** compilation fails

#### Scenario: Callback for every frame
- **GIVEN** a callback that writes a counter of the application and increases it
- **WHEN** `process()` is called twice
- **THEN** the frames hold two consecutive numbers

### Requirement: Calculated length and checksum
The writer SHALL set `length` to the size of the bytes in its range, and then `checksum` to the result of `Calculate` over the final bytes of its range. The callback cannot give either. If the field cannot hold the result, `process()` returns `field_invalid_length` or `checksum_invalid`.

#### Scenario: Ranges that cover each other
- **GIVEN** a one-byte `length` over a `size::implicit` field and an 8-bit sum, where the sum covers the `length` and the field
- **WHEN** `41 42` is written
- **THEN** the frame is `03 41 42 86`

#### Scenario: Checksum written before its range
- **GIVEN** an 8-bit sum followed by the two-byte field that it covers
- **WHEN** `41 42` is written
- **THEN** the frame is `83 41 42`

#### Scenario: Range too large for the length
- **WHEN** a one-byte binary `length` covers 300 written bytes
- **THEN** the call returns `field_invalid_length`

#### Scenario: Checksum too large for its field
- **WHEN** the sum of the range is 131, and the `checksum` has two decimal digits
- **THEN** the call returns `checksum_invalid`

### Requirement: Written escapes
In a `text`, the writer SHALL put the escape of the innermost enclosure around it before each closing marker and each escape, from left to right, but not before an opening marker. If the quotes have no escape, the text is written as given. Escapes are content: a prefix counts them, and they take room in a fixed size. They protect every text only if the closing marker has one byte.

#### Scenario: Marker and escape in a text
- **GIVEN** the marker `"` and the escape `\`
- **WHEN** `C:\"x"` is written
- **THEN** the element is `"C:\\\"x\""`

#### Scenario: Opening marker in a text
- **GIVEN** the opening marker `[`, the closing marker `]`, and the escape `\`
- **WHEN** `a[b]c` is written
- **THEN** the element is `[a[b\]c]`

#### Scenario: Escape equal to the marker
- **GIVEN** quotes whose marker and escape are both `"`
- **WHEN** `a"b` is written
- **THEN** the element is `"a""b"`

#### Scenario: Text that ends like a longer closing marker
- **GIVEN** the opening marker `<<`, the closing marker `>>`, and the escape `%%`
- **WHEN** `a>` is written
- **THEN** the element is `<<a>>>`, although the parser finds the closing marker one byte earlier

#### Scenario: Text in two enclosures
- **GIVEN** a list in double quotes, whose elements are texts in brackets, both with the escape `\`
- **WHEN** `a"b` is written
- **THEN** the element is `"[a"b]"`, and the parser reads the same text back

#### Scenario: Text in an enclosed list
- **GIVEN** a comma-delimited list of `text` in one enclosure, with the marker `"` and the escape `\`
- **WHEN** `a"b` and `c` are written
- **THEN** the element is `"a\"b,c"`

#### Scenario: Escape behind a prefix
- **GIVEN** an enclosed implicit list of `text` with a one-byte prefix, with the marker `"` and the escape `\`
- **WHEN** `a"b` is written
- **THEN** the prefix is 4, and `a\"b` follows it

#### Scenario: Quotes without an escape
- **GIVEN** the marker `"` and no escape
- **WHEN** `a"b` is written
- **THEN** the element is `"a"b"`

### Requirement: Values are not searched
The writer SHALL NOT search values for separators, terminators, or markers, or compare the header with other messages. It writes the values as given, even if the parser would read another frame. The same holds for a prefix, `length`, or `checksum` that it calculates: its bytes may equal a terminator or marker. The application gives values that fit the schema.

#### Scenario: Separator in a value without quotes
- **GIVEN** a comma-delimited tuple of a `size::implicit` text and a number, terminated by a newline
- **WHEN** `Kyiv, UA` and 42 are written
- **THEN** the frame is `Kyiv, UA,42\n`

#### Scenario: Empty value without quotes
- **GIVEN** the same frame
- **WHEN** an empty text and 42 are written
- **THEN** the frame is `,42\n`, which the parser reads as an omitted text

#### Scenario: Prefix equal to a terminator
- **GIVEN** a list terminated by a newline, whose texts have a one-byte prefix
- **WHEN** a text of ten bytes is written
- **THEN** the call succeeds, although the prefix `0A` is the terminator

#### Scenario: Checksum equal to the stop marker
- **GIVEN** a frame of `size::implicit` `bytes`, an 8-bit sum over them, and `stop<3>`
- **WHEN** `01 02` is written
- **THEN** the frame is `01 02 03 03`, although the parser finds the marker one byte earlier

#### Scenario: Header of another message
- **GIVEN** a message for command 1 and a `match::always` message
- **WHEN** the second message is written with the command 1
- **THEN** the call succeeds

## REMOVED Requirements

### Requirement: Widths fixed by the schema
**Reason**: Slots are gone. "Written content of a fixed size" replaces it.
**Migration**: None.
