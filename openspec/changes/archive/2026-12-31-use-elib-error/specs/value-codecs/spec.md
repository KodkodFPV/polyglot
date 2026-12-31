# Spec Delta

## MODIFIED Requirements

### Requirement: Codec contract
A codec SHALL provide `value_type`, `accepts_size(size)`, `decode(bytes)` returning `std::expected<T, polyglot::error>`, and `encode(value, bytes)` returning `std::expected<std::size_t, polyglot::error>`. `encode` writes the value at the start of `bytes`, returns how many bytes it wrote, and MUST NOT change the bytes after them. The type of a `value` or `checksum` MUST equal `value_type`.

#### Scenario: [compile-check] Provided codecs
- **WHEN** a library codec is used through the contract
- **THEN** `decode` and `encode` have the stated result types

#### Scenario: [compile-check] Type mismatch
- **WHEN** a `value<int, ...>` uses a codec whose `value_type` is `std::uint8_t`
- **THEN** the declaration is rejected

#### Scenario: Spare output bytes
- **WHEN** any ASCII codec encodes a value into an output that is two bytes longer than the text
- **THEN** it returns the size of the text, and the last two bytes are unchanged

#### Scenario: [compile-check] Bare ID as the error type
- **WHEN** a `value`, a `length`, a `checksum`, or a size prefix uses a codec whose `decode` or `encode` returns a `std::expected` with the error type `err::id`
- **THEN** the declaration is rejected
