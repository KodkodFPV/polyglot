# polyglot

Polyglot is a C++23, header-only framework for describing and processing text and binary frames. A frame schema defines the order of its fields, their wire boundaries, and the codecs used to decode values. The application owns the buffers and transport; protocol-specific layers can interpret the resulting bytes and values.

## Start here

A schema describes the bytes on the wire in order. For example:

```text
02 | 02 | 41 42 | 03
│    │    │       └─ Stop marker
│    │    └───────── Two payload bytes
│    └────────────── One-byte Length: payload occupies two bytes
└─────────────────── Start marker
```

The corresponding field layout is `Start → Length → Bytes → Stop`. The [step-by-step guide](docs/guide.md) builds this schema and explains how its boundaries are resolved. The [schema reference](docs/schema.md) defines the field model, parsing, and codecs.

## What the schema provides

- Optional fixed markers for the start and end of a frame.
- Fixed, locally length-prefixed, terminated, and region-bounded fields.
- Opaque `Bytes` fields and codec-decoded `Value` fields.
- `Enum` fields that map preset byte sequences to typed values within the same four size policies.
- Optional `Length` and `Checksum` fields over declared field ranges.
- Recursive composition through `Field`, bounded `List`, and heterogeneous `Tuple`, with local IDs and ID-based field access.
- Split policies for adjacent, fixed-width, or delimited elements, with exact child slots and configurable byte-sequence enclosures and escape prefixes.

The framing core does not define commands or own an input stream. Applications and protocol-specific layers decide what the payload bytes mean.

> **Status:** The recursive type model, the parser, and ID-based frame data access are implemented and covered by tests. A writer is not yet available.

## CMake integration

```cmake
add_subdirectory(third_party/polyglot)
target_link_libraries(your_target PRIVATE polyglot)
```

The `polyglot` target provides the public headers and requires C++23. It is an interface library, so building that target alone does not compile the headers.
