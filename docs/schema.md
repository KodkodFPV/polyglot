# Frame schema reference

This page records the agreed target model and behavior, including features not yet implemented. It is the authoritative schema contract. The type declarations in `fields/` and `policy/` describe the new model; parser, accessors, validation, and tests are still being migrated. The writer remains planned. Examples of the target access API below are design examples, not claims of current availability.

## Schema model

`Frame<Fields...>` is the ordered sequence of top-level wire fields. Data enters a frame through `Field<ID, Element>`. Service fields `Start`, `Stop`, `Delimiter`, `Length`, and `Checksum` remain direct frame members without a `Field` wrapper.

`Field` attaches an ID to an element description by public inheritance. It exposes `id` and `ElementT`; it does not add another runtime value or another wire region. Its element is `Bytes`, `Value`, `Enum`, `List`, or `Tuple`. A nested `Field` is not an element description.

`Bytes<SizePolicy>`, `Value<Element, SizePolicy, Codec>`, and `Enum<Element, SizePolicy, Cases...>` describe individual data elements without IDs. `Bytes` stores an optional span in `value`. `Value` and `Enum` store optional decoded values; they are not decoded again on each access.

`List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>` repeats one description. It has no ID of its own. `MinNum` and `MaxNum` specify the allowed number of element positions, inclusively; equality requests an exact count. `MaxNum` is also the storage capacity, so there is no separate `Capacity` parameter. `Storage` is `std::array<Element, MaxNum>`, `elements` stores the instances, and `count` records the number of positions used. `ElementT`, `SplitPolicyT`, `min_num`, and `max_num` expose the configuration. Skipped positions count toward `count` and the bounds.

`Tuple<SizePolicy, SplitPolicy, Fields...>` describes a fixed ordered set of heterogeneous, named fields. Each member is a `Field<ID, Element>`. `Storage` is `std::tuple<Fields...>`, stored in `elements`. A tuple has no ID until wrapped in a `Field`.

Descriptions compose recursively: a list may repeat a tuple or another list; a tuple field may contain a list or another tuple. A list repeats an unwrapped description, not a `Field` with a new ID for every repetition.

### ID scopes and access

IDs must be unique among the immediate `Field` members of one `Frame` or `Tuple`, regardless of element kind. Separate scopes may reuse IDs. Repeated tuple records in a list share the same schema and internal IDs. Service fields have no IDs.

Use `get<ID>()` for a local field in a frame or tuple and `get<Index>()` for a zero-based list position. Both arguments are compile-time constants. The compiler checks the list capacity. Callers must ensure `Index < size()` before accessing a position.

```cpp
data.get<RootID::Records>().get<2>().get<RecordID::Signal>();
```

Exact return types and how a getter exposes an unpopulated leaf remain to be specified. Access must preserve the ability to inspect missing values; a successful frame callback does not imply that every optional leaf is populated. The old kind-specific and positional `FrameData` getters are legacy API, not the target access model. Positional access for fields is not planned.

Wire positions still exist for the `From` / `To` ranges of top-level `Length` and `Checksum`. Nested members do not flatten into this numbering: an outer `Field` containing a container occupies one top-level position.

### Composition example

The following describes a length-prefixed list of fixed-width records. Internal IDs are local to each record.

```cpp
using namespace polyglot;
using U8 = codec::bin::IntegerLE<std::uint8_t>;
using I16 = codec::bin::IntegerLE<std::int16_t>;

enum class RootID { Records };
enum class RecordID { Channel, Signal };

using Channel = Field<RecordID::Channel, Value<std::uint8_t, size::Fixed<1>, U8>>;
using Signal = Field<RecordID::Signal, Value<std::int16_t, size::Fixed<2>, I16>>;
using Record = Tuple<size::Fixed<3>, split::Implicit, Channel, Signal>;
using Records = Field<RootID::Records, List<Record, 0, 8, size::Dynamic<1, U8>, split::Implicit>>;
using Packet = Frame<Records>;
```

The dynamic prefix counts payload bytes, not records. The list may contain zero through eight records. Its storage is fixed at eight records.

## Storage and omitted positions

No heap allocation or input accumulation is introduced. `Bytes` retains a `std::span<const std::uint8_t>` into application-owned input. Decoded `Value` and `Enum` results live in their element instances. A `Tuple` owns its members; a `List` owns a fixed-capacity array of element instances, including their nested storage.

For a separator-delimited container, an omitted position such as the middle position in `12,,34` is not decoded or assigned. A leaf retains `std::nullopt`; application code decides whether that omission is acceptable. In a tuple the third value still belongs to the third field. In a list there are three positions and `count == 3`, even though only two values are populated.

An omitted container and a present empty container have the same application-visible state. A list has `count == 0`; a tuple has cleared members recursively. No additional presence flag or `Optional` wrapper is required. The container's position in its parent still counts. The distinction is not retained for later serialization.

Values from the previous frame must be cleared before they could be mistaken for current results. An omitted field must never expose the previous frame's value. Resuming the same incomplete frame must preserve already parsed data and progress.

Omission of a separator-delimited position is distinct from explicitly parsing an element with zero value bytes under its size policy. Existing empty `Enum` cases and codecs accepting empty representations remain valid. Do not globally reject zero-sized elements.

Input bytes remain at stable addresses and unchanged while parsing is incomplete and while returned spans are used. The application processes data during the callback or retains the underlying storage or its own copies. Decoded references may be overwritten by later parsing. Copying a view does not make a snapshot.

## Fields

| Field                                                   | Wire representation                   | Role and placement                                             |
| :------------------------------------------------------ | :------------------------------------ | :------------------------------------------------------------- |
| `polyglot::Start<Bytes...>`                                | Its compile-time byte sequence.       | Optional start marker; first field if present.                 |
| `polyglot::Stop<Bytes...>`                                 | Its compile-time byte sequence.       | Optional end marker; last, except for an optional `Delimiter`. |
| `polyglot::Delimiter<Bytes...>`                            | Its compile-time byte sequence.       | Optional final frame delimiter; always last.                   |
| `polyglot::Length<From, To, N, Codec>`                     | An `N`-byte encoded count.            | Counts physical wire bytes of the inclusive field range.       |
| `polyglot::Checksum<Value, N, From, To, Codec, Calculate>` | An `N`-byte encoded checksum.         | Covers physical wire bytes of the inclusive field range.       |
| `polyglot::Field<ID, polyglot::Bytes<Policy>>`                              | A byte region determined by `Policy`. | Exposes opaque bytes to the layer above.                       |
| `polyglot::Field<ID, polyglot::Value<T, Policy, Codec>>`                    | A byte region determined by `Policy`. | Decodes its value bytes through `Codec` into `T`.              |
| `polyglot::Field<ID, polyglot::Enum<T, SizePolicy, Cases...>>`              | A preset sequence bounded by `SizePolicy`. | Maps a preset sequence to a value of type `T`. |

`Start`, `Stop`, and `Delimiter` have nonempty, compile-time sequences and fixed widths. `Length` and `Checksum` also have fixed widths, with `N > 0`. `Bytes` and `Value` accept `Fixed`, `Dynamic`, `Terminated`, and `ToRegionEnd`; `ShortestMatch` and `LongestMatch` are exclusive to `Enum`.

IDs belong to `Field` and are unique within each immediate `Frame` or `Tuple` scope, regardless of description type.

For `Value`, `T` must match `Codec::ValueT`.

`Enum` maps preset sequences to typed values during parsing; the stored result is reached through its enclosing field. Each `polyglot::Case<Value, Bytes...>` associates one value with a compile-time byte sequence; `T` need not be a C++ enum type. Case values must have type `T`, and the case list must be nonempty. `Enum` supports all six size policies and does not use a value codec.

`validate_structure` rejects duplicate case values and duplicate wire representations. For `Fixed<N>`, each sequence must contain at most `N` bytes; its wire representation is the sequence followed by zero bytes up to width `N`. Thus `{'A'}` and `{'A', 0}` collide for `Fixed<2>`. Other size policies compare sequences exactly, including their lengths and any zero bytes. Shared prefixes and individual empty sequences are allowed.

## Frame data access

The target access model is described under [ID scopes and access](#id-scopes-and-access). `FrameData` remains a non-owning view of the parser's frame. The [guide](guide.md#6-access-values-and-retain-data) retains examples of the legacy accessors during migration; those examples do not define the new ID or missing-value rules.

## Size policies

The `size::` namespace contains six policies. A policy describes the extent of one description, whether it is a leaf, list, or tuple. Each nesting level has its own extent. `ShortestMatch` and `LongestMatch` are exclusive to `Enum`.

| Policy                | Wire representation                          | Boundary of the value                                       |
| :-------------------- | :------------------------------------------- | :---------------------------------------------------------- |
| `Fixed<N>`            | Exactly `N > 0` value bytes.                     | Known at compile time.                                      |
| `Dynamic<N, Codec>`   | `N`-byte size prefix, then value.            | Decoded prefix gives the number of value bytes.             |
| `Terminated<Bytes...>` | Value, then the specified sequence.          | First occurrence of that sequence ends the value.           |
| `ToRegionEnd`         | Value, without a local prefix or terminator. | End of the bounded region supplied by the parent; at frame level, exclude fixed suffix fields. |
| `ShortestMatch`       | An `Enum` preset sequence. | First complete match, including an empty match. |
| `LongestMatch`        | An `Enum` preset sequence. | Longest complete match once longer candidates are excluded. |

`Fixed<N>` requires `N > 0`; `Fixed<0>` is rejected even inside a nonempty frame or container. For `Dynamic`, `N > 0` is the width of the **size prefix**, not the value. Its codec decodes that prefix. For `Terminated`, the terminating sequence is part of the field on the wire and must be nonempty. A `Value` codec receives only value bytes: neither a `Dynamic` prefix nor a `Terminated` terminator is passed to it.

When an element is explicitly parsed rather than skipped as an omitted position, it may have zero value bytes: a `Dynamic` prefix containing zero, an immediate `Terminated` terminator, or a `ToRegionEnd` extent of zero. `Bytes` exposes an empty span in these cases. For `Value`, the codec determines whether an empty representation is valid, including any configuration-time width check. The complete frame must still occupy at least one wire byte.

`size::Terminated<...>` and `polyglot::Delimiter<...>` serve different purposes. The former terminates one field; the latter is a separate field at the end of a frame. If both are declared, both sequences must appear on the wire.

| Field                            | Wire bytes | Exposed value                       |
| :------------------------------- | :--------- | :---------------------------------- |
| `Field<1, Bytes<size::Terminated<','>>>` | `61 62 2C` | `61 62`; `2C` terminates the field. |
| `Stop<'!'>`                      | `21`       | Separate end marker.                |
| `Delimiter<'\n'>`                | `0A`       | Separate final frame delimiter.     |

## Split policies and quotes

Size and split policies are independent. The size policy bounds the entire container; the split policy partitions its contents into element regions. Split widths and dynamic size prefixes count bytes. `MinNum` / `MaxNum` count list positions.

| Policy | Behavior at its container level |
| :----- | :------------------------------ |
| `split::Implicit` | Each element determines its own wire extent; the next starts immediately after the bytes it consumed. |
| `split::Fixed<N>` | Allocate exactly `N` bytes to each element; `N > 0`. |
| `split::Delimited<Bytes...>` | Separate positions by a nonempty byte sequence, excluding the separator from element data. |
| `split::Quoted<SplitPolicy, Quotes...>` | Add the configured quote rules to the base split policy at this level. |

An element's size policy operates inside the region supplied to it. For example, `Value<int, size::ToRegionEnd, Codec>` inside a delimited list receives the value bytes of one position, not the rest of the entire list.

`Implicit` works for simple elements as well as nested containers. An element may use a fixed width, its own length prefix, a terminator, or another self-determined extent. A repeated element that consumes no bytes cannot drive an unbounded repetition loop; this must be handled without banning empty fields in general.

Use a plain split policy when there are no quotes. A `Quoted` wrapper is optional and contains one or more rules:

```cpp
using DoubleQuote = split::Quote<split::Sequence<'"'>, split::Sequence<'\\'>>;
using SingleQuote = split::Quote<split::Sequence<'\''>>;
using Parameters = split::Quoted<split::Delimited<','>, DoubleQuote, SingleQuote>;
```

`Sequence<Bytes...>` describes a compile-time byte sequence. `Quote<Marker, Escape = Sequence<>>` holds one rule: the same nonempty marker sequence opens and closes the quoted region, and the escape sequence is a prefix placed before that marker to make it content instead of a boundary. Both sequences may contain multiple bytes. An empty escape means that rule has no escaping. Each kind of quote has its own escape sequence.

At an element's beginning, a matching opening marker selects the active quote rule. That rule's marker closes the region; other quote kinds inside it are ordinary content. The active rule's `Escape + Marker` does not close it. Separators inside the quoted region do not split that element. An unquoted element uses the base split policy.

Outer quote markers are excluded from the span passed to the element. Escape bytes remain in the input and in raw views; identifying an escaped marker does not remove bytes or perform string unescaping. A codec or protocol-specific layer may interpret escaped content. No C-style escape repertoire such as `\n` or `\xNN` is implied.

Quote and split rules are local to their container; they are not inherited by all descendants. Nested containers use their own policies on their own regions. Enabling quotes at one level does not automatically make an outer frame terminator quote-aware.

## Nested processing and frame delivery

Processing follows wire order in depth-first order. Complete the current nested element before moving to its next sibling. There is no requirement to build a separate parse tree or copy the input.

There are two ways to determine a container's consumed extent. If its boundary is known independently of its children, the parser uses that boundary to provide a bounded region and parses the children within it. If its boundary is determined by its children, the parser invokes them in order and derives the container's consumed extent from the bytes they consume. The second case must work before the complete container region is available; a nested child can return `FrameNotReady`, so resumable progress cannot be assumed to exist only at the frame-field level. The exact representation of that nested progress remains open.

The parent chooses how to invoke a child parser. When the child's wire boundary is already known, bounded parsing receives the complete region of that one frame field or container member, not a slice trimmed to the bytes the child will consume. The child applies its own size policy and returns its consumed byte count; it may consume only part of the supplied region. When the boundary is not known beforehand, the child determines its extent from its own size policy and returns the consumed byte count. In both cases, the parent advances its cursor by that count.

Boundaries are local to each nesting level. The frame parser supplies a complete `List` or `Tuple` field region when that boundary is already known; otherwise, the container derives its extent while parsing its children. The container parser determines the regions of its children using its own split policy. `ToRegionEnd` consumes all bytes from its current cursor to the end of a bounded region supplied to it. It does not inspect or subtract later frame fields; the parent establishes the applicable region before invoking it.

For an explicitly delimited region, the parent first identifies its boundary, accounting for its quote rules, and then processes the element within that region. With `Implicit`, the element determines its consumed wire extent and returns it to the parent. A boundary scan may read bytes that the element subsequently processes again; this is not another payload buffer.

For the conceptual input `12,"1,2,3",34`, an outer comma-separated tuple can process the first number, locate the quoted second region, pass `1,2,3` to an inner comma-separated list, then process the final number. The inner commas never become outer positions.

`process()` continues to receive accumulated application-owned input and report consumed bytes or an error. A callback runs once after the frame and applicable validations succeed; it may contain omitted values. `FrameNotReady` preserves progress and skips delivery. Other errors reset progress and skip delivery. Before callback delivery, save the consumed count and reset parsing cursors. The parser owns no transport, resynchronization policy, or accumulating buffer.

## Decisions still open

These points are not settled by the available types and must not be silently treated as established behavior:

- Whether an exact list count establishes a boundary by itself or only validates a separately bounded region; how `MinNum` applies when the entire list position is omitted.
- Leading/trailing separators, a completely empty delimited region, and the treatment of unused bytes in an allocated element region.
- Selection when quote, escape, and separator sequences overlap or share prefixes; repeated escape prefixes and malformed quoted regions.
- Quote-aware interaction with an outer size terminator, and unambiguous framing of nested containers that reuse separators without protecting their boundaries.
- The representation of resumable nested parser progress and the exact error/result API for missing values and count violations.
- Writer API, selection among allowed quote rules, escape emission, and the canonical encoding of omitted or empty containers.

The agreed requirement is to use the same schema for reading and writing, without modifying application-owned input or adding heap allocation. No particular unresolved writer signature or normalization rule is part of the contract yet.

## Enum parsing

For `Fixed<N>`, the parser reads exactly `N` bytes. A case matches when its sequence matches the beginning of that field and every remaining byte is zero. For example, a case containing `OK` matches `4F 4B 00 00` with `Fixed<4>`, but not `4F 4B 20 20`. Insufficient input returns `FrameNotReady`; a complete field with no matching padded case returns `FieldInvalidEnum`.

For `Dynamic`, `Terminated`, and `ToRegionEnd`, the parser first resolves the field boundary, then compares all value bytes with each case sequence, including its length. Local size prefixes and terminators are excluded from matching but included in consumed bytes and covered `Length` / `Checksum` ranges. No zero padding is removed for these policies. An unresolved boundary or incomplete field returns `FrameNotReady`; a complete field without an exact case returns `FieldInvalidEnum`. Size resolution errors, such as an invalid local length prefix, retain their usual error codes.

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

`From` and `To` are **inclusive, zero-based field positions**. They are not field IDs or paths into nested containers. A `Length` value is the total number of physical wire bytes occupied by the fields in its range. A `Checksum` calculation receives the physical bytes of the fields in its range; the checksum field itself must lie outside that range.

Physical bytes include a `Dynamic` size prefix and a `Terminated` terminating sequence whenever those fields fall in the range. For example, if a range contains `Field<1, Bytes<size::Dynamic<1, U8>>>` encoded as `02 41 42`, that field contributes three bytes to the range length and all three bytes to the checksum input.

Place `Length` before the fields whose extent it establishes. A `Length` over `ToRegionEnd` can define that field's boundary only when it precedes `ToRegionEnd` and its range includes it. The `Checksum` field uses `Value`, `Codec`, and `Calculate` to decode the received checksum and calculate a comparable value from `std::span<const std::uint8_t>`.

## Structural rules

The rules below are target validation requirements. Rules about service-field order and frame-level `ToRegionEnd` apply to the enclosing `Frame`; they must not be applied globally across all nested containers. A nested region already bounded by its parent can use `ToRegionEnd` without its own frame marker.

| Area           | Rule                                                                                                          |
| :------------- | :------------------------------------------------------------------------------------------------------------ |
| Frame          | `Frame<>` is invalid; at least one supported field is required.                                               |
| Wire size      | `Fixed<N>` requires `N > 0`; the complete frame must consume at least one wire byte.           |
| Markers        | At most one each of `Start`, `Stop`, and `Delimiter`.                                                         |
| Marker order   | `Start` is first; `Delimiter` is last; `Stop` is last before an optional `Delimiter`.                         |
| Range fields   | At most one `Length` and at most one `Checksum`. Their inclusive ranges must be ordered and inside the frame. |
| Checksum range | A `Checksum` range cannot contain its own field.                                                              |
| IDs            | Immediate `Field` members have unique IDs within their `Frame` or `Tuple`, regardless of kind.                                                  |
| Enum cases     | Values and wire representations are unique; sequences must fit `Fixed<N>`.                                 |
| ToRegionEnd    | At most one field may use `size::ToRegionEnd`. Only `size::Fixed<N>` fields may follow it.                      |

The `Fixed<N>` template rejects `N == 0` directly. Matching policies with empty cases can pass structural validation and consume zero bytes at runtime. After all fields and applicable length and checksum checks succeed, `Parser::process()` rejects a total consumed size of zero with `FrameInvalidSize`, resets its parsing cursors, and skips the callback. This check applies to the whole frame; individual empty fields remain valid within a nonempty frame.

At frame level, `ToRegionEnd` needs a known frame boundary. A preceding `Length` whose range includes `ToRegionEnd` can supply it. Otherwise, a following `Stop` or `Delimiter` marker can supply it. If none exists, the schema is invalid. A frame made entirely of known-width or locally bounded fields does not need `ToRegionEnd`.

For example, this layout can be resolved when `Length` defines the frame end:

```text
Length | Field<1, Bytes<size::ToRegionEnd>> | Checksum (2 bytes) | Stop (2 bytes)
         └─ frame end minus the four fixed suffix bytes ───────────────┘
```

The end of the currently available input is **not** a frame boundary. If a marker or terminator can occur inside a value, the format must define escaping or another rule that removes the ambiguity. A first-match delimiter ends the field at its first occurrence; the framing core does not invent an escape convention.

### Valid and invalid layouts

| Layout                                                  | Result                                       | Reason                                         |
| :------------------------------------------------------ | :------------------------------------------- | :--------------------------------------------- |
| `Start → Field<1, Bytes<Fixed<2>>> → Stop`                     | Valid                                        | Every width is known.                          |
| `Field<1, Bytes<Fixed<0>>>`                                    | Invalid | `Fixed<0>` is forbidden regardless of surrounding fields. |
| `Field<1, Bytes<Fixed<0>>> → Field<2, Bytes<Fixed<0>>>`                | Invalid | `Fixed<0>` is forbidden regardless of surrounding fields. |
| `Field<1, Bytes<Fixed<0>>> → Field<2, Bytes<Fixed<1>>>`                | Invalid | `Fixed<0>` is forbidden regardless of surrounding fields. |
| `Field<1, Bytes<Fixed<0>>> → Stop`                             | Invalid | `Fixed<0>` is forbidden regardless of surrounding fields. |
| `Length → Field<1, Bytes<ToRegionEnd>>`                          | Valid when the length range includes `Bytes` | `Length` establishes the frame boundary.       |
| `Field<1, Bytes<ToRegionEnd>> → Stop`                            | Valid                                        | The following marker establishes the boundary. |
| `Field<1, Bytes<ToRegionEnd>> → Field<2, Bytes<Dynamic<1, U8>>> → Stop` | Invalid                                      | A non-fixed field follows `ToRegionEnd`.         |
| `Field<1, Bytes<ToRegionEnd>>`                                   | Invalid                                      | No length or marker establishes the frame end. |
| `Field<1, Bytes<ToRegionEnd>> → Field<2, Bytes<ToRegionEnd>> → Stop`      | Invalid                                      | Only one `ToRegionEnd` field is allowed.         |

## Codec width validation

Each codec provides a compile-time `accepts_size(size)` check. `size::Dynamic<N, SizeCodec>` checks its size prefix against `N`, regardless of whether it belongs to a `Bytes`, `Value`, `Enum`, `List`, or `Tuple`. `Length` and `Checksum` check their fixed widths against their codecs. `Value<T, Fixed<N>, Codec>` checks `N` against its value codec. A rejected known width is a template constraint error.

The value width of a `Value` with `Dynamic`, `Terminated`, or `ToRegionEnd` is known only during parsing. Its codec checks the actual input span then. For ASCII codecs with value-dependent representation lengths, `accepts_size()` may return `true` for every width; encoding still rejects a buffer too small for the particular value.
