# Spec Delta

## MODIFIED Requirements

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
