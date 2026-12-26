# Spec Delta

## ADDED Requirements

### Requirement: Schema without data
A schema SHALL be described by its type alone. An object of a frame, a field, an element, a message, or `contents` MUST NOT hold data, neither settings nor parsed values.

#### Scenario: [compile-check] Empty schema types
- **WHEN** a frame with every framing field, a `bytes`, a `value`, an `enumeration`, a `tuple`, a `list`, and `contents` is examined
- **THEN** the frame and each of its members are empty types

## MODIFIED Requirements

### Requirement: Caller-owned storage
Parsing SHALL NOT use the heap or copy payload bytes. The parser MUST own fixed storage for the values of all fields and their descendants, with room for `MaxNum` elements in every list.

#### Scenario: Bytes refer to the input
- **WHEN** a frame with `bytes` fields of every size policy is parsed
- **THEN** each span points into the input, and the input is unchanged

#### Scenario: [compile-check] List storage
- **WHEN** a list has `MaxNum` 4
- **THEN** its storage is an array of four results

### Requirement: Message storage
The parser SHALL own storage for one message of `contents` at a time, large enough for any listed message, and MUST NOT use the heap.

#### Scenario: [compile-check] Shared storage
- **WHEN** `contents` lists two messages, each with a list of 64 elements
- **THEN** its storage is smaller than that of the two messages together
