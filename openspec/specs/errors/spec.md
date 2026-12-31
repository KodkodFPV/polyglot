# errors Specification

## Purpose

Defines how a call reports that it gave no result: the type of the error, and the number, text, and context that let an application handle errors of several libraries in one place.

## Requirements

### Requirement: Error type
A call in which only one module can fail SHALL return a `std::expected` with `elib::error` of its enumeration: `get` of a text with `err::data`, a library codec with `err::codec`, and a field without a codec with `err::field`. The error type of both `process()`, of `fill`, and of a field or a size prefix with a codec is `polyglot::error`, which is `elib::error_code_ext`. An error compares directly with an ID.

#### Scenario: [compile-check] Result types
- **WHEN** the result types of both `process()` calls, of `fill`, of `get` of a text in a frame, a tuple, and a list, of every library codec, and of `decode` and `encode` of every kind of field are examined
- **THEN** each has the stated error type

#### Scenario: Comparison with an ID
- **GIVEN** a frame with `start<2>` and a one-byte `value`
- **WHEN** the decoder receives only `02`
- **THEN** the error equals `decoder::frame_not_ready`

### Requirement: Numbers of the IDs
An ID of any module MUST NOT have the value 0, because elib reads 0 as success.

#### Scenario: Every ID is a failure
- **WHEN** an `elib::error` holds any ID of any module
- **THEN** its number is not 0, and it reports a failure

### Requirement: Text of an error
Every ID of every module SHALL have a short English text that `message()` returns. It is a constant: it needs no memory of the application and stays valid for the whole program. Its wording is not a part of the contract.

#### Scenario: Every ID has a text
- **WHEN** the text of any ID of any module is read
- **THEN** it is not empty

### Requirement: Common error code
An error of a module SHALL convert to `polyglot::error` without further arguments and keep its number and text. Its context names the module and does not change: `0x504C4743` ("PLGC") for `codec`, `0x504C4746` ("PLGF") for `field`, `0x504C4744` ("PLGD") for `decoder`, `0x504C4745` ("PLGE") for `encoder`, and `0x504C4756` ("PLGV") for `data`. The first three bytes are the same for all of polyglot.

#### Scenario: Every ID as a common code
- **WHEN** an error with any ID of any module converts to `polyglot::error`
- **THEN** the code is a failure with the number and the text of this ID and the context of its module

#### Scenario: Equal numbers in two modules
- **WHEN** two IDs of different modules with the same number convert to `polyglot::error`
- **THEN** the codes are not equal

#### Scenario: Errors of the calls
- **WHEN** `process()` of the decoder, `process()` of the encoder, and `get` of a text fail
- **THEN** each error is a `polyglot::error`, or converts to one, with the number and the text of its ID and the context of its module

### Requirement: Modules of errors
Each module SHALL have an enumeration of its own in `polyglot::err`: `codec`, `field`, `decoder`, `encoder`, and `data`. The specifications leave out `err::`, so `codec::invalid_size` stands for `err::codec::invalid_size`.

#### Scenario: [compile-check] Error of another module
- **WHEN** an ID of the decoder is given as the error of a library codec
- **THEN** it does not convert to the error type of the codec

### Requirement: Errors pass unchanged
An error SHALL leave every call as the module that found it returned it, with its number, text, and context. No call replaces it with another error. This includes the errors of the application from a codec, also that of a `length`, a `checksum`, or a size prefix, and from the callback of an encoder.

#### Scenario: One error through three calls
- **GIVEN** a text of three characters with the size `implicit`, and an output of two bytes
- **WHEN** the codec, the field, and the encoder of a frame with this field write it
- **THEN** each returns `codec::output_buffer_too_small`

#### Scenario: Error of an own codec
- **GIVEN** a `value` whose codec rejects one byte and one value with an error of the application
- **WHEN** the decoder receives this byte, and the encoder gets this value
- **THEN** both calls return this error unchanged

#### Scenario: Own codec in a calculated field
- **GIVEN** a `length`, a `checksum`, and a size prefix whose codec rejects one byte and one number with an error of the application
- **WHEN** the decoder receives this byte, and the encoder has to write this number
- **THEN** each call returns this error unchanged
