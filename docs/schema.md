# Frame schema reference

This page is the reference for the current `polyglot` field model and `FrameData` access API. For a concrete walk-through, start with [Build a frame schema](guide.md). The parser delivers validated frames through a registered callback. The writer is still planned.

## Schema model

`schema::Frame<Fields...>` is an ordered list of fields. Their order is their order on the wire. Field positions start at zero; they are separate from application-defined `Bytes`, `Value`, and `Enum` IDs.

Each field occupies a region of the wire format. For `Bytes`, `Value`, and `Enum`, an explicitly supplied size policy determines that region; none has a default size policy. Structural checks are defined in `schema/check/structure.hpp`; codec-width configuration checks are defined in `schema/check/config.hpp`.

## Fields

| Field                                                   | Wire representation                   | Role and placement                                             |
| :------------------------------------------------------ | :------------------------------------ | :------------------------------------------------------------- |
| `field::Start<Bytes...>`                                | Its compile-time byte sequence.       | Optional start marker; first field if present.                 |
| `field::Stop<Bytes...>`                                 | Its compile-time byte sequence.       | Optional end marker; last, except for an optional `Delimiter`. |
| `field::Delimiter<Bytes...>`                            | Its compile-time byte sequence.       | Optional final frame delimiter; always last.                   |
| `field::Length<From, To, N, Codec>`                     | An `N`-byte encoded count.            | Counts physical wire bytes of the inclusive field range.       |
| `field::Checksum<From, To, N, Value, Codec, Calculate>` | An `N`-byte encoded checksum.         | Covers physical wire bytes of the inclusive field range.       |
| `field::Bytes<ID, Policy>`                              | A byte region determined by `Policy`. | Exposes opaque bytes to the layer above.                       |
| `field::Value<T, ID, Policy, Codec>`                    | A byte region determined by `Policy`. | Decodes its value bytes through `Codec` into `T`.              |
| `field::Enum<T, ID, SizePolicy, Cases...>`              | A preset sequence bounded by `SizePolicy`. | Maps a preset sequence to a value of type `T`. |

`Start`, `Stop`, and `Delimiter` have nonempty, compile-time sequences and fixed widths. `Length` and `Checksum` also have fixed widths, with `N > 0`. `Bytes` and `Value` accept `Fixed`, `Dynamic`, `Terminated`, and `Remaining`; `ShortestMatch` and `LongestMatch` are exclusive to `Enum`.

IDs must be unique within each of `Bytes`, `Value`, and `Enum`. The same ID may occur once in each kind.

For `Value`, `T` must match `Codec::ValueT`.

`Enum` maps preset sequences to typed values during parsing and exposes the result through `FrameData::get_enum`. Each `field::Case<Value, Bytes...>` associates one value with a compile-time byte sequence; `T` need not be a C++ enum type. Case values must have type `T`, and the case list must be nonempty. `Enum` supports all six size policies and does not use a value codec.

`validate_structure` rejects duplicate case values and duplicate wire representations. For `Fixed<N>`, each sequence must contain at most `N` bytes; its wire representation is the sequence followed by zero bytes up to width `N`. Thus `{'A'}` and `{'A', 0}` collide for `Fixed<2>`. Other size policies compare sequences exactly, including their lengths and any zero bytes. Shared prefixes and individual empty sequences are allowed.

## Frame data access

Include `polyglot/schema/frame_data.hpp` to use `schema::FrameData<Frame>`. It stores a const reference to a `Frame` and provides read-only access to its `Bytes`, `Value`, and `Enum` fields. The parser creates this view over its own frame and passes it to the registered callback once per validated frame.

| Method | Result |
| :----- | :----- |
| `get_bytes<ID>()` | `std::span<const std::uint8_t>` |
| `get_value<ID>()` | `const T&`, where `T` is the field's decoded type |
| `get_enum<ID>()` | `const T&`, where `T` is the `Enum` value type |
| `get_bytes(std::size_t position)` | `std::expected<std::span<const std::uint8_t>, err::ID>` |
| `get_value<T>(std::size_t position)` | `std::expected<std::reference_wrapper<const T>, err::ID>` |
| `get_enum<T>(std::size_t position)` | `std::expected<std::reference_wrapper<const T>, err::ID>` |

Template IDs are resolved at compile time; an ID absent from the requested field kind causes a compilation error. A `Bytes`, a `Value`, and an `Enum` may share an ID; each getter accesses only its own field kind. Getters by ID access populated fields directly, as guaranteed in a successful parser callback.

Runtime positions count **all fields in the complete schema**, starting at zero, including markers, lengths, and checksums. They are neither IDs nor indices into a filtered collection. `get_value<T>(position)` and `get_enum<T>(position)` require an exact type match and do not convert values. Use `result->get()` to access the referenced value after checking success.

| Runtime access condition | Result |
| :----------------------- | :----- |
| Position outside the frame | `FieldInvalidIndex` |
| Position refers to the wrong field kind | `FieldInvalidIndex` |
| Requested `T` differs from the `Value` or `Enum` type | `FieldInvalidIndex` |
| Matching field has no stored value yet | `FieldNotReady` |
| A populated `Bytes` field contains zero bytes | Success with an empty span |

`FieldNotReady` describes an unpopulated field accessed through `FrameData`. `FrameNotReady` is returned by `Parser::process()` when more input is needed. `FrameData` itself does not validate a frame; the parser performs validation before delivering it.

The view owns no frame or payload data. Its getters expose spans into the application's input and references to decoded values in the frame. See the [guide](guide.md#6-access-values-and-retain-data) for lifetimes and callback behavior.

## Size policies

The `size::` namespace contains six policies. A policy describes the extent of one field, not the extent of every frame.

| Policy                | Wire representation                          | Boundary of the value                                       |
| :-------------------- | :------------------------------------------- | :---------------------------------------------------------- |
| `Fixed<N>`            | Exactly `N` value bytes.                     | Known at compile time.                                      |
| `Dynamic<N, Codec>`   | `N`-byte size prefix, then value.            | Decoded prefix gives the number of value bytes.             |
| `Terminated<Bytes...>` | Value, then the specified sequence.          | First occurrence of that sequence ends the value.           |
| `Remaining`           | Value, without a local prefix or terminator. | Known frame end, excluding any following fixed-size fields. |
| `ShortestMatch`       | An `Enum` preset sequence. | First complete match, including an empty match. |
| `LongestMatch`        | An `Enum` preset sequence. | Longest complete match once longer candidates are excluded. |

For `Dynamic`, `N > 0` is the width of the **size prefix**, not the value. Its codec decodes that prefix. For `Terminated`, the terminating sequence is part of the field on the wire and must be nonempty. A `Value` codec receives only value bytes: neither a `Dynamic` prefix nor a `Terminated` terminator is passed to it.

Individual fields may have zero value bytes: `Fixed<0>`, a `Dynamic` prefix containing zero, an immediate `Terminated` terminator, or a `Remaining` extent of zero. `Bytes` exposes an empty span in these cases. For `Value`, the codec determines whether an empty representation is valid, including any configuration-time width check. The complete frame must still occupy at least one wire byte.

`size::Terminated<...>` and `field::Delimiter<...>` serve different purposes. The former terminates one field; the latter is a separate field at the end of a frame. If both are declared, both sequences must appear on the wire.

| Field                            | Wire bytes | Exposed value                       |
| :------------------------------- | :--------- | :---------------------------------- |
| `Bytes<1, size::Terminated<','>>` | `61 62 2C` | `61 62`; `2C` terminates the field. |
| `Stop<'!'>`                      | `21`       | Separate end marker.                |
| `Delimiter<'\n'>`                | `0A`       | Separate final frame delimiter.     |

## Enum parsing

For `Fixed<N>`, the parser reads exactly `N` bytes. A case matches when its sequence matches the beginning of that field and every remaining byte is zero. For example, a case containing `OK` matches `4F 4B 00 00` with `Fixed<4>`, but not `4F 4B 20 20`. Insufficient input returns `FrameNotReady`; a complete field with no matching padded case returns `FieldInvalidEnum`.

For `Dynamic`, `Terminated`, and `Remaining`, the parser first resolves the field boundary, then compares all value bytes with each case sequence, including its length. Local size prefixes and terminators are excluded from matching but included in consumed bytes and covered `Length` / `Checksum` ranges. No zero padding is removed for these policies. An unresolved boundary or incomplete field returns `FrameNotReady`; a complete field without an exact case returns `FieldInvalidEnum`. Size resolution errors, such as an invalid local length prefix, retain their usual error codes.

`ShortestMatch` and `LongestMatch` need no local prefix or terminator. Case entries are sorted by sequence length at compile time. Parsing examines them from shortest to longest or longest to shortest, respectively, independently of declaration order:

- A candidate that disagrees with the available input prefix is skipped.
- A matching prefix with too few bytes for that candidate returns `FrameNotReady` immediately.
- A complete match stores its value and consumes exactly its sequence length, leaving any following bytes untouched.
- If every candidate is excluded, parsing returns `FieldInvalidEnum`.

For cases `A` and `AB`, the results at this field are:

| Available input | `ShortestMatch` | `LongestMatch` |
| :--------------- | :-------------- | :------------- |
| Empty | `FrameNotReady` | `FrameNotReady` |
| `A` | Select `A`, consume 1 byte | `FrameNotReady`: `AB` is still possible |
| `AB` | Select `A`, leave `B` | Select `AB`, consume 2 bytes |
| `AX` | Select `A`, leave `X` | Select `A`, leave `X` |
| `X` | `FieldInvalidEnum` | `FieldInvalidEnum` |

Matching does not use following schema fields to choose a case and does not retry another case when a later field fails. In particular, `LongestMatch` cannot treat the current end of input as proof that a longer candidate is absent.

An empty case matches immediately with `ShortestMatch`, even when bytes are available. With `LongestMatch`, it is a fallback after all nonempty candidates are excluded; a still-possible nonempty candidate causes `FrameNotReady`. With bounded policies, an empty case requires zero value bytes, or all-zero padding for `Fixed<N>`. Empty fields are allowed, but a complete parse consuming zero bytes is rejected as described below.

## `Length` and `Checksum` ranges

`From` and `To` are **inclusive, zero-based field positions**. They are not `Bytes`, `Value`, or `Enum` IDs. A `Length` value is the total number of physical wire bytes occupied by the fields in its range. A `Checksum` calculation receives the physical bytes of the fields in its range; the checksum field itself must lie outside that range.

Physical bytes include a `Dynamic` size prefix and a `Terminated` terminating sequence whenever those fields fall in the range. For example, if a range contains `Bytes<1, size::Dynamic<1, U8>>` encoded as `02 41 42`, that field contributes three bytes to the range length and all three bytes to the checksum input.

Place `Length` before the fields whose extent it establishes. A `Length` over `Remaining` can define that field's boundary only when it precedes `Remaining` and its range includes it. The `Checksum` field uses `Value`, `Codec`, and `Calculate` to decode the received checksum and calculate a comparable value from `std::span<const std::uint8_t>`.

## Structural rules

| Area           | Rule                                                                                                          |
| :------------- | :------------------------------------------------------------------------------------------------------------ |
| Frame          | `Frame<>` is invalid; at least one supported field is required.                                               |
| Wire size      | A frame consisting entirely of `Fixed<0>` fields is invalid; individual empty fields are allowed.           |
| Markers        | At most one each of `Start`, `Stop`, and `Delimiter`.                                                         |
| Marker order   | `Start` is first; `Delimiter` is last; `Stop` is last before an optional `Delimiter`.                         |
| Range fields   | At most one `Length` and at most one `Checksum`. Their inclusive ranges must be ordered and inside the frame. |
| Checksum range | A `Checksum` range cannot contain its own field.                                                              |
| IDs            | IDs are unique within each of `Bytes`, `Value`, and `Enum`.                                                  |
| Enum cases     | Values and wire representations are unique; sequences must fit `Fixed<N>`.                                 |
| Remaining      | At most one field may use `size::Remaining`. Only `size::Fixed<N>` fields may follow it.                      |

`validate_structure` rejects an all-zero fixed-width frame with the diagnostic `Frame: wire size must not be zero`. Matching policies with empty cases can pass structural validation and consume zero bytes at runtime. After all fields and applicable length and checksum checks succeed, `Parser::process()` rejects a total consumed size of zero with `FrameInvalidSize`, resets its parsing cursors, and skips the callback. This check applies to the whole frame; individual empty fields remain valid within a nonempty frame.

`Remaining` needs a known frame boundary. A preceding `Length` whose range includes `Remaining` can supply it. Otherwise, a following `Stop` or `Delimiter` marker can supply it. If none exists, the schema is invalid. A frame made entirely of known-width or locally bounded fields does not need `Remaining`.

For example, this layout can be resolved when `Length` defines the frame end:

```text
Length | Bytes<1, size::Remaining> | Checksum (2 bytes) | Stop (2 bytes)
         └─ frame end minus the four fixed suffix bytes ───────────────┘
```

The end of the currently available input is **not** a frame boundary. If a marker or terminator can occur inside a value, the format must define escaping or another rule that removes the ambiguity. A first-match delimiter ends the field at its first occurrence; the framing core does not invent an escape convention.

### Valid and invalid layouts

| Layout                                                  | Result                                       | Reason                                         |
| :------------------------------------------------------ | :------------------------------------------- | :--------------------------------------------- |
| `Start → Bytes<1, Fixed<2>> → Stop`                     | Valid                                        | Every width is known.                          |
| `Bytes<1, Fixed<0>>`                                    | Invalid                                      | The entire frame occupies zero wire bytes.     |
| `Bytes<1, Fixed<0>> → Bytes<2, Fixed<0>>`                | Invalid                                      | Multiple empty fields still occupy zero bytes. |
| `Bytes<1, Fixed<0>> → Bytes<2, Fixed<1>>`                | Valid                                        | The second field occupies one wire byte.       |
| `Bytes<1, Fixed<0>> → Stop`                             | Valid                                        | The marker gives the frame a positive width.   |
| `Length → Bytes<1, Remaining>`                          | Valid when the length range includes `Bytes` | `Length` establishes the frame boundary.       |
| `Bytes<1, Remaining> → Stop`                            | Valid                                        | The following marker establishes the boundary. |
| `Bytes<1, Remaining> → Bytes<2, Dynamic<1, U8>> → Stop` | Invalid                                      | A non-fixed field follows `Remaining`.         |
| `Bytes<1, Remaining>`                                   | Invalid                                      | No length or marker establishes the frame end. |
| `Bytes<1, Remaining> → Bytes<2, Remaining> → Stop`      | Invalid                                      | Only one `Remaining` field is allowed.         |

## Codec width validation

Configuration validation calls a codec's `accepts_size(size)` when that function exists. It checks the known wire widths of `Length`, `Checksum`, and `Value` with `Fixed<N>`. For a `Bytes` or `Value` with `Dynamic<N, SizeCodec>`, it checks that `SizeCodec` accepts the `N` bytes of the local size prefix.

The value width of a `Dynamic`, `Terminated`, or `Remaining` field is known only while parsing, so configuration validation cannot check its `Value` codec against that width. A codec without `accepts_size(size)` has no configuration-time width restriction.

For `Enum<T, ID, Dynamic<N, SizeCodec>, Cases...>`, configuration validation also checks that `SizeCodec` accepts the `N` bytes of the size prefix.
