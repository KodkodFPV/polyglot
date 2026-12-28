# Spec Delta

## Purpose

Defines the writer call: how a frame is built in the buffer of the application, what the writer adds to the given values, how a message is chosen, and which errors a call returns.

## ADDED Requirements

### Requirement: One written frame per call
`process(output)` SHALL write one frame at the start of `output` and return a `std::span<const std::uint8_t>` of exactly its bytes, or an error. The bytes of `output` behind the frame are unspecified. The writer MUST NOT use the heap or keep a reference to `output`. The application owns the buffer and sends the bytes.

#### Scenario: Frame in a larger buffer
- **GIVEN** a frame of `start<2>`, `bytes` with the size `fixed<2>`, and `stop<3>`
- **WHEN** `41 42` is written into a buffer of six bytes
- **THEN** the result is `02 41 42 03` and starts at the first byte of the buffer

#### Scenario: Several frames in one buffer
- **WHEN** a second call gets the part of the buffer behind the first frame
- **THEN** both frames stand one after the other, and the first result still shows the first frame

### Requirement: Writer construction
`writer(frame, callback)` SHALL take the schema from the type of `frame` and store the callback by value. It MUST accept the same schemas as the parser. Each `process()` calls the callback once with a `frame_builder<Frame>&` and ignores its return value.

#### Scenario: One schema for both directions
- **GIVEN** a frame with every framing field, a nested tuple, and a list
- **WHEN** it is written, and the parser gets the result
- **THEN** the parser consumes the whole result and delivers the same values

#### Scenario: Schema that the parser rejects
- **WHEN** a writer is declared for a frame whose only field is `bytes<size::to_region_end>`
- **THEN** the schema is rejected at compile time

#### Scenario: Unsuitable writer callback
- **WHEN** the callback accepts an `int` instead of the builder
- **THEN** compilation fails

#### Scenario: Callback for every frame
- **GIVEN** a callback that writes a counter of the application and increases it
- **WHEN** `process()` is called twice
- **THEN** the frames hold two consecutive numbers

### Requirement: Bytes around the values
The writer SHALL write the fields in the order of the schema and add every marker, separator, terminator, and size prefix that the schema states. A prefix holds the size of the content as written. If it cannot state that size, `process()` returns `field_invalid_length`.

#### Scenario: Separators and a terminator
- **GIVEN** a comma-delimited tuple of a `text` and two decimal numbers, terminated by a newline
- **WHEN** `home`, 1, and 42 are written
- **THEN** the frame is `home,1,42\n`

#### Scenario: Prefix of a list
- **GIVEN** a list with a one-byte prefix, whose records hold an 8-bit and a little-endian 16-bit value
- **WHEN** the records 1 with -50 and 2 with -70 are written
- **THEN** the frame is `06 01 CE FF 02 BA FF`

#### Scenario: Content too large for the prefix
- **WHEN** 300 bytes are written behind a one-byte binary prefix
- **THEN** the call returns `field_invalid_length`

### Requirement: Calculated length and checksum
The writer SHALL set `length` to the size of the bytes in its range, and then `checksum` to the result of `Calculate` over the final bytes of its range. The callback cannot give either. If the field cannot hold the result, `process()` returns `field_invalid_length` or `checksum_invalid`.

#### Scenario: Ranges that cover each other
- **GIVEN** a one-byte `length` over a `to_region_end` field and an 8-bit sum, where the sum covers the `length` and the field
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

### Requirement: Named message
For a frame with `contents`, `process<Message>(output)` SHALL write the message that the application names, and call the callback with a `frame_builder<Frame, Message>&`. The callback MUST accept the messages that the application writes, but not the others. Without a message, or with one that the frame does not list, the call MUST NOT compile.

#### Scenario: Message by its type
- **GIVEN** a `length` over `contents`, a one-byte command, and a message for command 1 with a little-endian 16-bit value
- **WHEN** this message is written with the value 100
- **THEN** the frame is `02 01 64 00`

#### Scenario: Overload for each message
- **GIVEN** a callback with one overload for each of two messages
- **WHEN** the second message is written
- **THEN** only the overload for the second message runs

#### Scenario: Message of another frame
- **WHEN** `process` names a `content` that the frame does not list
- **THEN** compilation fails

#### Scenario: Missing message name
- **WHEN** `process(output)` is called without a message for a frame with `contents`
- **THEN** compilation fails

### Requirement: Key of a written message
The writer SHALL write every header field that the match policy of the message names, with the value from the policy. The callback MUST NOT give a value for such a field, but it names the quotes of a `quoted` one. It gives the other header fields together with the fields of the message.

#### Scenario: Key of two fields
- **GIVEN** a header with a class, an ID, and a sequence number, and a message that requires class 1 and ID 7
- **WHEN** the callback gives only the sequence number 5 and the fields of the message
- **THEN** the header is `01 07 05`

#### Scenario: Message without conditions
- **GIVEN** a `length` over `contents`, a one-byte command, and a `match::always` message of `bytes`
- **WHEN** the callback gives the command 9 and the byte `FF`
- **THEN** the frame is `01 09 FF`

#### Scenario: Key given by the callback
- **WHEN** the callback gives a header field that the match policy names
- **THEN** compilation fails

### Requirement: Written enclosures
The writer SHALL put the opening marker of the named quotes before the content of the element and the closing marker behind it. `bytes` are written between them as given, so they must already hold their escapes, as the parser returns them.

#### Scenario: Different markers
- **GIVEN** a quoted `text` with the opening marker `[` and the closing marker `]`
- **WHEN** `a,b` is written
- **THEN** the element is `[a,b]`

#### Scenario: Enclosure around a list
- **GIVEN** a comma-delimited list in double quotes
- **WHEN** 1, 2, and 3 are written
- **THEN** the element is `"1,2,3"`

#### Scenario: Escaped bytes
- **GIVEN** quoted `bytes` with the marker `"` and the escape `\`
- **WHEN** `a\"b` is written
- **THEN** the element is `"a\"b"`

### Requirement: Written escapes
In a `text`, the writer SHALL put the escape of the innermost enclosure around it before each closing marker and each escape, from left to right, but not before an opening marker. If the quotes have no escape, the text is written as given. Escapes are content: a prefix counts them, and they take room in a fixed size. They protect every text only in a single enclosure whose closing marker has one byte.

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
- **THEN** the element is `"[a"b]"`, although the parser finds the end of the outer enclosure in the text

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
- **GIVEN** a comma-delimited tuple of a `to_region_end` text and a number, terminated by a newline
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
- **GIVEN** a frame of `to_region_end` `bytes`, an 8-bit sum over them, and `stop<3>`
- **WHEN** `01 02` is written
- **THEN** the frame is `01 02 03 03`, although the parser finds the marker one byte earlier

#### Scenario: Header of another message
- **GIVEN** a message for command 1 and a `match::always` message
- **WHEN** the second message is written with the command 1
- **THEN** the call succeeds

### Requirement: Widths fixed by the schema
An element in a slot of `split::fixed<N>`, and the content of a container with the size `fixed<N>`, MUST take exactly that width; otherwise `process()` returns `field_invalid_size`. A `to_region_end` `value` whose width the schema fixes in this way SHALL be written like one with the size `fixed` of that width. If its codec has an `encoded_size`, so SHALL a `value` with a prefix, a terminator, or quotes, in the width that they leave.

#### Scenario: Text shorter than its slot
- **GIVEN** a four-byte slot with a `to_region_end` text
- **WHEN** `ab` is written
- **THEN** the slot is `61 62 00 00`

#### Scenario: Integer wider than its slot
- **GIVEN** a three-byte slot with a `to_region_end` value and a 32-bit `integer_be`
- **WHEN** 258 is written
- **THEN** the slot is `00 01 02`

#### Scenario: Integer with a prefix in a slot
- **GIVEN** a four-byte slot, and a value with a one-byte prefix and a 32-bit `integer_be`
- **WHEN** 258 is written
- **THEN** the slot is `03 00 01 02`

#### Scenario: Only member of a known size
- **GIVEN** a comma-delimited tuple with the size `fixed<3>`, whose only member is a `to_region_end` value with a 32-bit `integer_be`
- **WHEN** 258 is written
- **THEN** the content is `00 01 02`

#### Scenario: Integer beside another delimited member
- **GIVEN** a comma-delimited tuple with the size `fixed<6>`, of two `bytes` and a `to_region_end` value with a 32-bit `integer_be`
- **WHEN** 258 is written
- **THEN** the call returns `field_invalid_size`, because several delimited positions share the size, and none of them has a fixed width

#### Scenario: Bytes shorter than their slot
- **GIVEN** a four-byte slot with `to_region_end` `bytes`
- **WHEN** three bytes are written
- **THEN** the call returns `field_invalid_size`, because the parser could not tell padding from content

#### Scenario: Container that is not full
- **GIVEN** a list of two-byte records with the size `fixed<6>`
- **WHEN** two records are written
- **THEN** the call returns `field_invalid_size`

### Requirement: Errors of a writer call
`process()` SHALL return the first error and no frame; `output` is then unspecified. An error from `encode` of a field is returned unchanged, and an `output` that is too small gives `codec_value_out_of_range`. An exception from the callback reaches the caller. None of these MUST affect the next call.

#### Scenario: Smallest output
- **GIVEN** a frame of seven bytes
- **WHEN** it is written into seven and then into six bytes
- **THEN** the first call succeeds, and the second returns `codec_value_out_of_range`

#### Scenario: Value that its field rejects
- **WHEN** a character above `7F` is written to a `text`, or a value without a case to an `enumeration`
- **THEN** the calls return `codec_invalid_character` and `field_invalid_enum`

#### Scenario: Frame after an error
- **WHEN** one call returns an error or its callback throws, and the next call writes valid values
- **THEN** the next call returns its complete frame
