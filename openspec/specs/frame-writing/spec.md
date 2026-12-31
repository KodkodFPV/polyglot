# frame-writing Specification

## Purpose

Defines the encoder call: how a frame is built in the buffer of the application, what the encoder adds to the given values, how a message is chosen, and which errors a call returns.

## Requirements

### Requirement: One written frame per call
`process(output)` SHALL write one frame at the start of `output` and return a `std::span<const std::uint8_t>` of exactly its bytes, or an error. The bytes of `output` behind the frame are unspecified. The encoder MUST NOT use the heap or keep a reference to `output`. The application owns the buffer and sends the bytes.

#### Scenario: Frame in a larger buffer
- **GIVEN** a frame of `start<2>`, `bytes` with the size `fixed<2>`, and `stop<3>`
- **WHEN** `41 42` is written into a buffer of six bytes
- **THEN** the result is `02 41 42 03` and starts at the first byte of the buffer

#### Scenario: Several frames in one buffer
- **WHEN** a second call gets the part of the buffer behind the first frame
- **THEN** both frames stand one after the other, and the first result still shows the first frame

### Requirement: Encoder construction
`encoder(frame, callback)` SHALL take the schema from the type of `frame` and store the callback by value. It MUST accept the same schemas as the decoder. Each `process()` calls the callback once with a `frame_builder<Frame>&` and returns its result.

#### Scenario: One schema for both directions
- **GIVEN** a frame with every framing field, a nested tuple, and a list
- **WHEN** it is written, and the decoder gets the result
- **THEN** the decoder consumes the whole result and delivers the same values

#### Scenario: Schema that the decoder rejects
- **WHEN** an encoder is declared for a frame whose only field is `bytes<size::implicit>`
- **THEN** the schema is rejected at compile time

#### Scenario: Unsuitable encoder callback
- **WHEN** the callback accepts an `int` instead of the builder
- **THEN** compilation fails

#### Scenario: Callback for every frame
- **GIVEN** a callback that writes a counter of the application and increases it
- **WHEN** `process()` is called twice
- **THEN** the frames hold two consecutive numbers

### Requirement: Bytes around the values
The encoder SHALL write the fields in the order of the schema and add every marker, separator, terminator, and size prefix that the schema states. A prefix holds the size of the content as written. If the number type of its codec cannot hold that size, `process()` returns `field::invalid_length`.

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
- **THEN** the call returns `field::invalid_length`

### Requirement: Calculated length and checksum
The encoder SHALL set `length` to the size of the bytes in its range, and then `checksum` to the result of `Calculate` over the final bytes of its range. The callback cannot give either. If the number type of the length cannot hold the size, `process()` returns `field::invalid_length`. An error of the codec of either field is returned unchanged.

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
- **THEN** the call returns `field::invalid_length`

#### Scenario: Checksum too large for its field
- **WHEN** the sum of the range is 131, and the `checksum` has two decimal digits
- **THEN** the call returns `codec::output_buffer_too_small`, the error of the codec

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
The encoder SHALL write every header field that the match policy of the message names, with the value from the policy. The callback MUST NOT give a value for such a field, but it names the quotes of a `quoted` one. It gives the other header fields together with the fields of the message.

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
The encoder SHALL put the opening marker of the named quotes before the content of the element and the closing marker behind it. `bytes` are written between them as given, so they must already hold their escapes, as the decoder returns them.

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
In a `text`, the encoder SHALL put the escape of the innermost enclosure around it before each closing marker and each escape, from left to right, but not before an opening marker. If the quotes have no escape, the text is written as given. Escapes are content: a prefix counts them, and they take room in a fixed size. They protect every text only if the closing marker has one byte.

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
- **THEN** the element is `<<a>>>`, although the decoder finds the closing marker one byte earlier

#### Scenario: Text in two enclosures
- **GIVEN** a list in double quotes, whose elements are texts in brackets, both with the escape `\`
- **WHEN** `a"b` is written
- **THEN** the element is `"[a"b]"`, and the decoder reads the same text back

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
The encoder SHALL NOT search values for separators, terminators, or markers, or compare the header with other messages. It writes the values as given, even if the decoder would read another frame. The same holds for a prefix, `length`, or `checksum` that it calculates: its bytes may equal a terminator or marker. The application gives values that fit the schema.

#### Scenario: Separator in a value without quotes
- **GIVEN** a comma-delimited tuple of a `size::implicit` text and a number, terminated by a newline
- **WHEN** `Kyiv, UA` and 42 are written
- **THEN** the frame is `Kyiv, UA,42\n`

#### Scenario: Empty value without quotes
- **GIVEN** the same frame
- **WHEN** an empty text and 42 are written
- **THEN** the frame is `,42\n`, which the decoder reads as an omitted text

#### Scenario: Prefix equal to a terminator
- **GIVEN** a list terminated by a newline, whose texts have a one-byte prefix
- **WHEN** a text of ten bytes is written
- **THEN** the call succeeds, although the prefix `0A` is the terminator

#### Scenario: Checksum equal to the stop marker
- **GIVEN** a frame of `size::implicit` `bytes`, an 8-bit sum over them, and `stop<3>`
- **WHEN** `01 02` is written
- **THEN** the frame is `01 02 03 03`, although the decoder finds the marker one byte earlier

#### Scenario: Header of another message
- **GIVEN** a message for command 1 and a `match::always` message
- **WHEN** the second message is written with the command 1
- **THEN** the call succeeds

### Requirement: Errors of an encoder call
`process()` SHALL return the first error and no frame; `output` is then unspecified. An error from `encode` of a field is returned unchanged. An `output` that is too small gives `codec::output_buffer_too_small` if a codec finds no room for its value, and otherwise `field::output_buffer_too_small`. It MUST NOT affect the next call.

#### Scenario: Smallest output
- **GIVEN** a frame of seven bytes
- **WHEN** it is written into seven and then into six bytes
- **THEN** the first call succeeds, and the second returns `field::output_buffer_too_small`

#### Scenario: Any part without room
- **WHEN** the output ends inside a marker, a size prefix, an escape, a separator, a terminator, a binary number, or an ASCII number or a text of an open size
- **THEN** the call returns `codec::output_buffer_too_small` for the ASCII number and the text, and `field::output_buffer_too_small` for the others

#### Scenario: Value wider than its field
- **GIVEN** a decimal `value` with the size `fixed<2>`, and an output of 32 bytes
- **WHEN** 123 is written
- **THEN** the call returns `codec::output_buffer_too_small`, because the codec gets only the two bytes of the field

#### Scenario: Escaped text wider than its field
- **GIVEN** a text with the size `fixed<4>` in a list whose quotes have an escape, and an output of 512 bytes
- **WHEN** `abc` and a closing marker are written, which take five bytes with the escape
- **THEN** the call returns `field::output_buffer_too_small`

#### Scenario: Value that its field rejects
- **WHEN** a character above `7F` is written to a `text`, or a value without a case to an `enumeration`
- **THEN** the calls return `codec::invalid_character` and `field::invalid_enum`

#### Scenario: Frame after an error
- **WHEN** one call returns an error, and the next call writes valid values
- **THEN** the next call returns its complete frame

### Requirement: Written content of a fixed size
The content of a container with the size `fixed<N>` MUST take exactly that width; otherwise `process()` returns `encoder::invalid_size`. Only an element that has the size `fixed` itself SHALL be filled with zeros.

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
- **THEN** the first content is `03 61 62 63`, and the second call returns `encoder::invalid_size`

#### Scenario: Container that is not full
- **GIVEN** a list of two-byte records with the size `fixed<6>`
- **WHEN** two records are written
- **THEN** the call returns `encoder::invalid_size`
