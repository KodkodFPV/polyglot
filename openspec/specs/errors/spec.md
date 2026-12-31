# errors Specification

## Purpose

Defines how a call reports that it gave no result: the type of the error, and the number, text, and context that let an application handle errors of several libraries in one place.

## Requirements

### Requirement: Error type
Every call that can fail SHALL return a `std::expected` with the error type `polyglot::error`, which is `elib::error<err::id>`: `process()` of the decoder and of the encoder, `fill`, and `get` of a text. The error compares directly with an `err::id`.

#### Scenario: [compile-check] Result types
- **WHEN** the result types of both `process()` calls, of `fill`, and of `get` of a text in a frame, a tuple, and a list are examined
- **THEN** each is a `std::expected` with the error type `polyglot::error`, and this is the same type as `elib::error<err::id>`

#### Scenario: Comparison with an ID
- **GIVEN** a frame with `start<2>` and a one-byte `value`
- **WHEN** the decoder receives only `02`
- **THEN** the error equals `err::id::frame_not_ready`, and its `value()` is this ID

### Requirement: Numbers of the IDs
An ID MUST NOT have the value 0, because elib reads 0 as success.

#### Scenario: Every ID is a failure
- **WHEN** an `elib::error<err::id>` holds any of the IDs
- **THEN** its number is not 0, and it reports a failure

### Requirement: Text of an error
Every ID SHALL have a short English text that `message()` returns. It is a constant: it needs no memory of the application and stays valid for the whole program. Its wording is not a part of the contract.

#### Scenario: Every ID has a text
- **WHEN** the text of any ID is read
- **THEN** it is not empty

### Requirement: Common error code
An error SHALL convert to `elib::error_code_ext` without further arguments. The code keeps the number and the text of the error, and its context is `0x504C4754` ("PLGT") for every ID. This context is public and does not change.

#### Scenario: Every ID as a common code
- **WHEN** an error with any of the IDs converts to `elib::error_code_ext`
- **THEN** the code is a failure with the number and the text of this ID and the context `0x504C4754`

#### Scenario: Errors of the calls
- **WHEN** `process()` of the decoder, `process()` of the encoder, and `get` of a text fail, and the error of each is passed on as an `elib::error_code_ext`
- **THEN** each code has the number and the text of its error and the context `0x504C4754`
