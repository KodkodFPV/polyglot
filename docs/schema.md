# Frame schema reference

This document defines the contract for Polyglot schemas and for parsing them. The parser implements it; the writer is planned. For an introduction, start with the [guide](guide.md).

## Contents

- [Schema model](#schema-model)
- [Regions and slots](#regions-and-slots)
- [Size policies](#size-policies)
- [Split policies](#split-policies)
- [Resolving ToRegionEnd](#resolving-toregionend)
- [Byte-sequence enclosure](#byte-sequence-enclosure)
- [Positions, omissions, and empty values](#positions-omissions-and-empty-values)
- [Framing fields and ranges](#framing-fields-and-ranges)
- [Enum parsing](#enum-parsing)
- [Codecs](#codecs)
- [Structural rules](#structural-rules)
- [Parsing](#parsing)
- [Frame data access](#frame-data-access)
- [Composition examples](#composition-examples)
- [Planned writer](#planned-writer)

## Schema model

`Frame<Fields...>` is an ordered sequence of top-level wire fields. It contains `Field<ID, Element>` members and framing fields: `Start`, `Stop`, `Delimiter`, `Length`, and `Checksum`. Framing fields may appear only directly in `Frame`.

`Field<ID, Element>` gives an element a local name. It adds no bytes and no parsing behavior of its own.

| Element                                                  | Purpose                            | Stored result                                            |
| :------------------------------------------------------- | :--------------------------------- | :------------------------------------------------------- |
| `Bytes<SizePolicy>`                                      | Opaque value bytes                 | Optional span into application-owned input               |
| `Value<T, SizePolicy, Codec>`                            | Decode value bytes through a codec | Optional value of type `T`                               |
| `Enum<T, SizePolicy, Cases...>`                          | Match preset byte sequences        | Optional value of type `T`                               |
| `Tuple<SizePolicy, SplitPolicy, Fields...>`              | Ordered heterogeneous members      | `Field` members in `elements`, a `std::tuple`            |
| `List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>` | Repeated elements                  | `std::array<Element, MaxNum>` in `elements`, and `count` |

Every element has a size policy; containers also have a split policy. Containers nest to any depth. A list repeats an unwrapped element description, so its repetitions have no IDs.

IDs are unique among the immediate `Field` members of one `Frame` or `Tuple`. Separate scopes may reuse them.

Parsing uses no heap and copies no payload. Containers own fixed storage for their descendants.

## Regions and slots

| Concept          | Meaning                                                                                                                                                                   |
| :--------------- | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| Permitted region | The byte interval in which a field may parse. Its end comes from the schema and the wire, never from the amount of available input.                                       |
| Wire extent      | All bytes consumed by a field, including its own size prefix or terminator.                                                                                               |
| Content          | The wire extent without the field's own prefix or terminator. Container content includes complete child representations, separators, enclosure markers, and escape bytes. |
| Exact slot       | A region assigned to one present child that the child must consume completely.                                                                                            |

The parent resolves separators, enclosures, and reserved suffixes, then passes a region to the child. The child applies its own size policy inside that region and cannot read beyond it.

Unused slot bytes are an error. The framing layer never ignores them or invents padding; only padding defined by a codec or an `Enum` case is accepted.

## Size policies

| Policy                       | Wire representation                          | How its end is established                      |
| :--------------------------- | :------------------------------------------- | :---------------------------------------------- |
| `size::Fixed<N>`             | Exactly `N` content bytes                    | Start offset plus `N`                           |
| `size::Dynamic<N, Codec>`    | `N` prefix bytes followed by content         | The decoded prefix gives the content byte count |
| `size::Terminated<Bytes...>` | Content followed by the terminator sequence  | The first complete occurrence of that sequence  |
| `size::ToRegionEnd`          | Content without a local prefix or terminator | The end assigned by the parent                  |

All sizes count bytes. A dynamic prefix excludes its own width: `02 41 42` under `Dynamic<1, U8>` occupies three wire bytes and exposes two value bytes.

`Terminated` ends at the first match even if a nested element or enclosure would read those bytes differently. The field consumes its terminator, so a framing `Delimiter` with the same bytes must occur separately.

Every policy except `Fixed` permits empty content. `Bytes` then exposes an empty span, while a `Value` codec must accept the empty representation. A valid frame still occupies at least one wire byte: only `ToRegionEnd` can have an empty wire extent, and at root its end comes from a `Length`, `Stop`, or `Delimiter` that occupies bytes itself.

### Terminator conflicts

An outer terminator scan examines every byte inside the container, whatever policies the children use. A descendant terminator that contains the complete terminator of an enclosing container would therefore end that container too early, and the schema is rejected. A shared prefix alone is allowed.

```cpp
// Invalid: the outer scan would consume the element's terminator.
using Invalid = List<Bytes<size::Terminated<0x00>>, 1, 4, size::Terminated<0x00>, split::Implicit>;

// Valid with respect to this rule: the terminator sequences differ.
using Valid = List<Bytes<size::Terminated<0x00>>, 1, 4, size::Terminated<0xFF>, split::Implicit>;
```

The same applies to a `Stop` or `Delimiter` that is [scanned for](#top-level-frames) to find a region's end. A marker checked at an already known position imposes no such restriction.

The separator of a container with more than one position follows the same rule, because the same scans would find it: it must not contain the container's own terminator, an enclosing container's terminator, or a scanned marker. An enclosing `Delimited` container scans its raw bytes too, so a nested terminator or separator must not contain its separator. `Quoted` lifts that last restriction for its own container, since an enclosure hides the element.

An `Enum` case under `Terminated` must not complete the terminator early, alone or together with the terminator that follows it. Other payload bytes are not checked against terminators, separators, or markers at compile time. The schema author must choose sequences that occur only where intended, including matches across a join: value `ab` followed by terminator `aba` gives `ababa`, whose first terminator starts at offset zero.

### Container size and element count

The size policy establishes a container's bytes, the split policy partitions them, and the resulting positions are then counted. A count never establishes a byte boundary, even when `MinNum == MaxNum`:

```cpp
// Needs a boundary from its parent.
List<Bytes<size::Fixed<2>>, 3, 3, size::ToRegionEnd, split::Implicit>

// Bounds itself at six bytes.
List<Bytes<size::Fixed<2>>, 3, 3, size::Fixed<6>, split::Implicit>
```

`MaxNum` is both the count limit and the storage capacity. `MinNum == 0` permits an empty list.

## Split policies

### Implicit

`split::Implicit` places children consecutively, without separators or padding. Each child reports its own wire extent.

A tuple parses its members in order and must exhaust its content. A list parses positions until its content is exhausted.

### Fixed slots

`split::Fixed<N>` assigns exactly `N` wire bytes to each position. A tuple with `K` members requires `K * N` content bytes; a list requires a multiple of `N`. For `split::Fixed<8>`:

| Child policy           | Required representation                                |
| :--------------------- | :----------------------------------------------------- |
| `size::Fixed<8>`       | Eight content bytes                                    |
| `size::Dynamic<1, U8>` | A prefix equal to 7, followed by seven content bytes   |
| `size::Terminated<0>`  | Its first zero terminator at the last byte of the slot |
| `size::ToRegionEnd`    | All eight bytes                                        |
| `size::Fixed<3>`       | Invalid: five slot bytes would remain unused           |

### Delimited slots

`split::Delimited<Bytes...>` separates positions with a byte sequence. A slot holds the bytes between separators, or between a separator and a container edge.

Separators are found before the child is parsed, from left to right and without overlap. A child prefix or terminator does not hide a separator; use [Quoted](#byte-sequence-enclosure) or another boundary for that. A slot containing `02 41 42` can hold `Dynamic<1, U8>`; a slot containing `01 41 42` cannot, because one byte remains.

## Resolving ToRegionEnd

A `ToRegionEnd` field consumes everything up to the end assigned by its parent. The schema must establish that end independently of the field itself.

### Exact child slots

Under `split::Fixed` and `split::Delimited`, every child has its own slot, so any number of siblings may use `ToRegionEnd`. The same holds for the interior of an enclosed element.

### Implicit tuples

A `ToRegionEnd` member may be followed only by members with statically known wire widths. The parent reserves that suffix first:

```text
10-byte content: Fixed<2> | ToRegionEnd | Fixed<1>
assigned widths:     2    |      7      |    1
```

Only a `Fixed<N>` size policy gives a known width. Under `Quoted<Implicit>` no width is known, because an optional enclosure may add markers.

### Implicit lists

A `ToRegionEnd` element requires `MaxNum == 1`, since nothing separates its repetitions. Nonempty content becomes one position; empty content has none.

### Top-level frames

A top-level `ToRegionEnd` field takes its end from the first available source:

1. A preceding `Length` whose range contains the field, when the fields after it through `To` have known wire widths.
2. The terminal `Stop`, or the terminal `Delimiter` if there is no `Stop`, when the fields before that marker have known wire widths.

The known suffix up to that source is reserved. The parser uses the first complete marker occurrence and does not backtrack to a later one.

When a `Length` supplies the end, the marker is checked at its resulting position instead of being searched for. With `Length<1, 1, 1, U8>`, a list of zero-terminated elements, and `Stop<0>`, the bytes `04 41 00 42 00 00` describe a four-byte list followed by its stop byte.

A `Length` placed after the field can validate its range but cannot supply its end.

| Layout                                                               | Result  | Reason                                   |
| :------------------------------------------------------------------- | :------ | :--------------------------------------- |
| Bounded implicit tuple: `Fixed<2>`, `ToRegionEnd`, `Fixed<1>`        | Valid   | Reserve the one-byte suffix              |
| Bounded implicit tuple: `ToRegionEnd`, `Dynamic`                     | Invalid | The suffix width is unknown              |
| Delimited tuple with several `ToRegionEnd` elements                  | Valid   | Each field has its own slot              |
| Root `ToRegionEnd` without `Length`, `Stop`, or `Delimiter`          | Invalid | Available input length is not a boundary |
| Root: `Length` covering only A, A `ToRegionEnd`, B `Dynamic`, `Stop` | Valid   | A's range ends before B                  |
| Root: `Length` covering only A, A and B `ToRegionEnd`, `Stop`        | Valid   | A uses the length; B uses the marker     |
| Root: A and B `ToRegionEnd`, `Stop`                                  | Invalid | Both need the same marker-bounded region |

## Byte-sequence enclosure

`split::Quoted<SplitPolicy, Quotes...>` adds optional enclosures to a base split policy. An enclosed element may contain bytes that would otherwise split it. Markers are arbitrary byte sequences, not only text quotation characters.

```cpp
using Marker = split::Sequence<0xAA, 0x55>;
using Escape = split::Sequence<0x7D, 0x7E>;
using Quote = split::Quote<Marker, Escape>;
using Split = split::Quoted<split::Delimited<0x0D, 0x0A>, Quote>;
```

`Quote<Marker, Escape = Sequence<>>` uses the same marker to open and close an element. An empty escape disables escaping.

### Recognition order

At the start of an element, the longest matching marker opens an enclosure. A marker later in an unquoted element is ordinary content.

Inside an enclosure, at each byte:

1. A complete `Escape + Marker` of the active quote is content and is consumed as a whole.
2. Otherwise a complete marker of the active quote closes the enclosure.
3. Otherwise the byte is content. Other quotes have no meaning here.

There is no escape for the escape sequence itself. If `Escape == Marker`, two adjacent markers inside an enclosure form an escaped marker.

### Interaction with each split

| Base split  | Enclosed representation                                                                                       |
| :---------- | :------------------------------------------------------------------------------------------------------------ |
| `Delimited` | Separators inside the enclosure are content. A separator or the container end must follow the closing marker. |
| `Fixed<N>`  | The slot's `N` bytes include both markers, and the closing marker must end the slot.                          |
| `Implicit`  | The next child starts right after the closing marker.                                                         |

Only the outer markers are removed before the child is parsed, and the child must consume the whole interior. Escape bytes stay in the content; a decoder above the framing layer removes them.

Markers count toward the container's content size. With a one-byte dynamic prefix, `"abc"` is encoded as `05 22 61 62 63 22`, and the child receives `61 62 63`.

In `Quoted<Fixed<N>>`, a `Fixed<K>` child must fit at least one form: `K == N` unquoted, or `K + 2 * M == N` with a marker of length `M`.

An enclosure never hides bytes from an outer boundary. `Tuple<size::Terminated<'\n'>, ...>` ends at its first newline even inside quotes; use an outer policy such as `Dynamic` if elements may contain newlines.

## Positions, omissions, and empty values

Empty `Delimited` content has zero positions. Nonempty content has one more position than its unprotected separators. With a comma separator and a double-quote marker:

| Content | Positions                                   |
| :------ | :------------------------------------------ |
| Empty   | Zero                                        |
| `a`     | One present position                        |
| `,`     | Two omitted positions                       |
| `a,`    | Present, omitted                            |
| `,a`    | Omitted, present                            |
| `a,,b`  | Present, omitted, present                   |
| `""`    | One present position with an empty interior |

An unquoted empty slot is **omitted**. It counts as a position, its element is cleared recursively, and none of the element's own rules apply. Neighboring positions do not shift.

An enclosed empty slot is **present**. Its element is parsed normally, so an empty interior satisfies `ToRegionEnd` but not `Fixed<N>`.

A tuple requires exactly its declared number of positions; missing trailing members are not filled in. A list requires `MinNum <= count <= MaxNum`, including omitted positions.

## Framing fields and ranges

| Field                                        | Wire representation          | Placement or meaning                      |
| :------------------------------------------- | :--------------------------- | :---------------------------------------- |
| `Start<Bytes...>`                            | Byte sequence                | First frame field                         |
| `Stop<Bytes...>`                             | Byte sequence                | Last field before an optional `Delimiter` |
| `Delimiter<Bytes...>`                        | Byte sequence                | Last frame field                          |
| `Length<From, To, N, Codec>`                 | An `N`-byte encoded count    | Physical wire size of an inclusive range  |
| `Checksum<T, N, From, To, Codec, Calculate>` | An `N`-byte encoded checksum | Calculation over an inclusive range       |

Each kind is optional and may appear once.

`From` and `To` are inclusive, zero-based positions of top-level frame fields, not IDs. A container is one position, and a range covers its complete wire representation. A length range may include the `Length` field itself; a checksum range must not include the `Checksum` field.

Once a `Length` is decoded, the end of its range is a hard bound for every later field it covers, whatever that field's size policy. The range must end exactly at that bound. For example, a length of `01` covering only `Bytes<size::Terminated<0>>`, followed by `41`, is invalid at once: another byte cannot extend the field.

## Enum parsing

`Enum<T, SizePolicy, Cases...>` matches value bytes against preset cases without a codec. Each case has a byte sequence and a value of exactly type `T`, which need not be a C++ enum.

With `Fixed<N>`, a case matches its sequence followed by zero bytes through width `N`: `OK` matches `4F 4B 00 00` under `Fixed<4>`. Cases that become identical after padding are duplicates.

With the other policies, the complete value bytes must equal the case, including any zero bytes. A case may be empty. The size policy resolves the value bytes first; matching never changes a field's boundary.

## Codecs

A codec converts between value bytes and a value of its `ValueT`. The framing layer slices prefixes, terminators, and enclosures, and never reorders bytes.

```cpp
static constexpr bool accepts_size(std::size_t size);
std::expected<T, err::ID> decode(std::span<const std::uint8_t> bytes) const;
std::optional<err::ID> encode(T value, std::span<std::uint8_t> bytes) const; // An empty optional means success.
```

Widths known from the schema are checked at compile time through `accepts_size`; other widths are checked by the codec while parsing.

A codec for sizes may also declare the largest value that an accepted width can represent. The integer codecs do. Without it, only the range of `T` limits a size.

```cpp
static constexpr T max_value(std::size_t size);
```

### Binary

| Codec                                      | Types                                       | Width                        |
| :----------------------------------------- | :------------------------------------------ | :--------------------------- |
| `codec::bin::IntegerLE<T>`, `IntegerBE<T>` | Signed and unsigned 8/16/32/64-bit integers | One byte through `sizeof(T)` |
| `codec::bin::FloatLE<T>`, `FloatBE<T>`     | IEEE 754 `float` and `double`               | Exactly 4 or 8 bytes         |

`LE` is least significant byte first, `BE` most significant byte first. Decoding a narrower signed integer extends its sign; encoding rejects a value that does not fit.

### ASCII text

`codec::ascii::Text` exposes a `std::string_view` into the input. It accepts 7-bit characters followed by optional `0x00` padding and requires a nonempty field. Encoding fills unused bytes with `0x00`.

### ASCII integers

`codec::ascii::Decimal<T>` writes digits at the start of the field and fills unused bytes with `0x00`. Decoding accepts `0x00` only after the digits.

`codec::ascii::Hexadecimal<T, Prefix, LetterCase, ZeroPadding>` works as follows:

- `Prefix` is `None`, `Lower` (`0x`), or `Upper` (`0X`). A configured prefix is both written and required.
- `LetterCase` is `Lower`, `Upper`, or `Mixed`. `Mixed` accepts both cases and writes lowercase.
- A sign precedes the prefix.
- `ZeroPadding = true` uses exactly `2 * sizeof(T)` digits; `false` writes the shortest form, with one digit for zero.
- Prefixed input longer than 19 bytes (`-0x` and 16 digits) returns `CodecInvalidFormat`, even when leading zeros make the value fit.
- Encoding leaves extra output bytes untouched and rejects an output that is too short. Decoding must receive only the representation itself.

`codec::ascii::Binary<T, Prefix>` writes one character per bit of `T`. It supports the same three prefix policies and accepts only its exact width, including the prefix.

### ASCII floating point

`codec::ascii::Float<T, Format, Precision>` supports `float` and `double`. `Format` is `std::chars_format::general` (the default), `fixed`, or `scientific`. `Precision` defaults to 6 and must be nonnegative; it follows `std::to_chars` and may round.

Encoding fills spare bytes with `0x00` and rejects a value that does not fit. Decoding follows `std::from_chars`, accepts infinity and NaN, accepts `0x00` only after the text, and rejects values outside the range of `T`. NaN payload bits are not preserved.

## Structural rules

`check::validate_structure` and the declarations themselves reject an invalid schema at compile time. The parser relies on that and does not repeat these checks.

| Area          | Required                                                                                                                                                                    |
| :------------ | :-------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Frame shape   | At least one field; framing fields only at root, at most one of each kind, in their required places                                                                         |
| Composition   | A tuple has at least one member; tuple members are `Field`; list elements are unwrapped elements                                                                            |
| IDs           | Unique among the immediate fields of each frame or tuple                                                                                                                    |
| Parameters    | Positive fixed sizes, prefix widths, and slot widths; nonempty terminators, separators, and framing markers                                                                 |
| Terminators   | No [conflict](#terminator-conflicts) with an enclosing container's terminator or separator, or a scanned framing marker                                                     |
| Separators    | With more than one position: no [conflict](#terminator-conflicts) with the container's own or an enclosing terminator, an enclosing separator, or a scanned framing marker  |
| Enclosures    | At least one quote; nonempty, distinct markers that also differ from the separator                                                                                          |
| Counts        | `MaxNum > 0` and `MinNum <= MaxNum`                                                                                                                                         |
| Ranges        | `From <= To`, both inside the frame; a checksum excludes itself                                                                                                             |
| `ToRegionEnd` | An independent end for every [ToRegionEnd](#resolving-toregionend)                                                                                                          |
| Known sizes   | An element can fill the width its parents fix: a slot, a fixed-size container, or what fixed siblings leave of it. Nested content counts, as do codec widths and enum cases |
| Stated sizes  | A `Dynamic` prefix or a `Length` can state the smallest size of its content or range                                                                                        |
| Codecs        | `T` matches `Codec::ValueT`; known widths are accepted; size codecs are unsigned                                                                                            |
| Enum cases    | At least one case, exact value types, unique values and representations, sequences that fit a fixed width and do not complete a terminator early                            |

Sequences conflict only when all their bytes are equal; a shared prefix is allowed.

Known-size checks take omission into account. A one-byte delimited tuple with two `Bytes<Fixed<8>>` members is valid, because a single comma represents both members as omitted.

Sizes are compared as ranges from the smallest to the largest possible content. A width inside the range that no combination of elements produces is not detected: three bytes for a delimited tuple with two `Bytes<Fixed<4>>` members pass the check, although only 1, 5, and 9 can occur.

## Parsing

`Parser(frame, callback)` stores both by value. The callback accepts `const FrameData<Frame>&`, and its return value is ignored. `Parser` can be neither copied nor moved.

`process()` receives a view of application-owned input and returns `std::expected<std::size_t, err::ID>`. A successful call parses one frame, validates its length and checksum, invokes the callback once, and returns the consumed byte count. On an error the callback does not run. Recovery and transport belong to the application.

Each call parses the frame from its first byte; nothing is kept between calls. After `FrameNotReady`, call `process()` again with the frame from its first byte and any new bytes appended. The buffer may move between calls.

`FrameNotReady` means that the frame needs more input. A size that contradicts its region is reported immediately, while a missing terminator is reported once its whole region has arrived. A container is split only after its whole content has arrived, so its elements never wait for input and their errors appear only then.

The callback must not call `process()` on the same parser: a nested call overwrites the delivered data and the consumed count. Callback exceptions propagate, so that call returns no consumed count.

| Error                    | Condition                                                                                                            |
| :----------------------- | :------------------------------------------------------------------------------------------------------------------- |
| `FieldInvalidLength`     | A decoded size prefix is unusable, or the declared or scanned frame extent contradicts a field                       |
| `FieldInvalidSize`       | A field cannot fit its permitted region, a present child leaves slot bytes unused, or a container misses its content |
| `FieldInvalidTerminator` | A region with a known end arrived without its required terminator                                                    |
| `FieldInvalidSeparator`  | A closing marker meets neither a separator nor the container end                                                     |
| `FieldInvalidQuote`      | An opened enclosure cannot close before a known end                                                                  |
| `FieldInvalidEnum`       | A complete field matches no declared case                                                                            |
| `ContainerInvalidCount`  | A position count falls outside the declared members or `MinNum`/`MaxNum`                                             |

## Frame data access

`get<ID>()` selects a field in its own scope, and a runtime index selects a list repetition:

```cpp
data.get<RootID::Records>()[2].get<RecordID::Signal>();
```

A leaf returns `const std::optional<T>&`: a byte span for `Bytes`, the decoded value for `Value` and `Enum`. An omitted leaf has no value. A container returns a view object by value; a list view also offers `size()`, `empty()`, and a compile-time `get<Index>()`. List positions from `size()` through the capacity are cleared, so reading them is safe.

The data is a view, not a snapshot. Decoded values are overwritten by the next `process()` call, and byte spans are valid only while the input bytes they refer to are. Copy whatever must outlive the callback.

## Composition examples

These examples use names from `polyglot`. `tests/compile_check.cpp` instantiates both of them.

### Length-prefixed binary records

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

The prefix counts record bytes, not records: six content bytes give two records, and zero gives an empty list. A length that is not divisible by three, or that needs more than eight records, is invalid.

### Nested delimited content

```cpp
using namespace polyglot;
using Rest = Bytes<size::ToRegionEnd>;
using DoubleQuote = split::Quote<split::Sequence<'"'>, split::Sequence<'\\'>>;
using Csv = split::Quoted<split::Delimited<','>, DoubleQuote>;

using Items = List<Rest, 0, 8, size::ToRegionEnd, split::Delimited<','>>;
using Row = Tuple<size::Terminated<'\n'>, Csv, Field<1, Rest>, Field<2, Items>, Field<3, Rest>>;
using Message = Frame<Start<'@'>, Field<10, Row>>;
```

For input `@12,"1,2,3",34\n` (`tests/parser_quoted.cpp` parses exactly this frame):

1. `Start` consumes `@`.
2. The row's terminator establishes its content before splitting.
3. The outer split produces three positions: `12`, `"1,2,3"`, and `34`.
4. Removing the second position's markers gives the slot `1,2,3`.
5. The nested list takes that slot and splits it into three elements.

## Planned writer

The writer will use the same schema and write into caller-owned storage. It must emit everything the schema declares, satisfy the same slot and count rules, and calculate length and checksum over physical wire ranges. A field that precedes the bytes it covers can be reserved and filled later. The application should be able to pass `Bytes` content or fill it in place, and receive the number of bytes written or an error.

It must reject a state that has no valid representation instead of dropping bytes, changing counts, or adding padding. One such state is a delimited list with exactly one omitted position, because empty content means zero positions.

The concrete API and the choice among several valid representations are still open.
