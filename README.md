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

The corresponding field layout is `Start → Length → Bytes → Stop`. The [step-by-step guide](docs/guide.md) builds this schema and explains how its boundaries are resolved. The [schema reference](docs/schema.md) lists every field, size policy, and structural rule.

## What the schema provides

- Optional fixed markers for the start and end of a frame.
- Fixed, locally length-prefixed, terminated, and frame-bounded fields.
- Opaque `Bytes` fields and codec-decoded `Value` fields.
- `Enum` fields that map preset byte sequences to typed values, with explicit boundaries or shortest/longest matching.
- Optional `Length` and `Checksum` fields over declared field ranges.

The framing core does not define commands or own an input stream. Applications and protocol-specific layers decide what the payload bytes mean.

> **Current status:** `Parser(frame, callback)` delivers each validated frame through `const schema::FrameData<Frame>&`, with `get_bytes`, `get_value`, and `get_enum` accessors. `process()` reports consumed bytes or an error. A writer is not yet available.

## CMake integration

```cmake
add_subdirectory(third_party/polyglot)
target_link_libraries(your_target PRIVATE polyglot)
```

The `polyglot` target provides the public headers and requires C++23. It is an interface library, so building that target alone does not compile the headers.
