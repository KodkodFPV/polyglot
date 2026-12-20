# Polyglot project guide

Read this file before changing the library. It records decisions from the design discussion. The recursive field model is agreed, while parser, accessors, checks, and tests are still being migrated. The writer is planned. Target behavior in docs/schema.md takes precedence over legacy implementation details.

## Change approval workflow

- For every request about library design or code, first present a concrete proposal in chat with a representative code example. Explain the API choice and any unresolved behavior.
- Do not edit library code, tests, or documentation in response to such a request until the user explicitly asks to apply the proposed change. A question such as "how should we do this?" is a request for a proposal, not permission to implement it.
- Once the user explicitly authorizes implementation, change only the agreed scope and report what was changed and verified.
- When the user specifies exact edits, make only those edits. Do not expand the scope to fix compilation, update related APIs, refactor, or make tests pass unless the user explicitly requests that work. If the requested edits leave the project unable to compile, report that result without making additional changes.
- Keep answers focused on the user's question. Do not repeat established constraints or add unrelated caveats merely for completeness; mention them only when the user asks or they directly affect the answer.

## Purpose and constraints

- Polyglot is a C++23, header-only library for framing text and binary protocols. Its core must parse received frames and serialize outgoing frames. Protocol-specific layers, such as binary payloads and AT-style commands, may be built on top.
- A frame's field order, field kinds, codecs, size policies, and marker byte sequences are known at compile time. Variable field lengths are resolved while parsing.
- Never use the heap. The application owns input and output buffers. Do not add hidden dynamic allocation, input accumulation, or transport ownership.
- Frame parsing and serialization must use the same frame schema. Keep transport I/O separate: the application decides how to receive and send bytes.
- Prefer small, explicit C++ constructs and readable compile-time checks. Introduce helpers only when they clarify repeated logic. Avoid extra framing mode enums, tag hierarchies, wrappers, or speculative abstractions.
- Match the existing code style. Make design changes incrementally and discuss unresolved behavior before locking it into the API.
- In code examples and edits, do not add cosmetic line breaks inside calls, lambda signatures, template arguments, or fold expressions. Keep an expression on one line when it is readable that way. For example, write `result = result.and_then([&](std::size_t cursor) -> std::expected<std::size_t, err::ID> {` without breaking after `and_then(`.

## Header includes

Standard headers in library code and tests follow this order. Include only the headers needed by the file; do not add unused headers to reproduce the full list.

```cpp
#include <cstdint>
#include <cstddef>
#include <cinttypes>
#include <cerrno>
#include <bit>
#include <limits>
#include <random>
#include <memory>
#include <type_traits>
#include <utility>
#include <concepts>
#include <iterator>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <ranges>
#include <charconv>
#include <array>
#include <string_view>
#include <span>
#include <optional>
#include <expected>
#include <system_error>
#include <functional>
#include <atomic>
#include <variant>
#include <chrono>
#include <sstream>
#include <cstdio>
#include <iostream>
#include <string>
#include <tuple>
#include <vector>
#include <experimental/scope>
```

Headers must include their direct dependencies and compile when included on their own.

## Framing schema

- `Frame<Fields...>` is the ordered sequence of wire fields and holds their configuration in a tuple. Keep `Frame` as a named type.
- `docs/schema.md` is the authoritative description of the field model, size policies, wire boundaries, valid combinations, and codec width checks. Keep the implementation, tests, and documentation consistent with it.
- `Frame` contains `Field<ID, Element>` and direct service fields `Start`, `Stop`, `Delimiter`, `Length`, and `Checksum`. Element descriptions are `Bytes`, `Value`, `Enum`, `List`, and `Tuple`; descriptions have no IDs. `Bytes` is opaque; `Value` uses a codec; `Enum` maps preset byte sequences to typed values. `Bytes`, `Value`, and `Enum` require an explicit size policy. Each field's wire extent is determined by its size policy, and value codecs receive only value bytes.
- `Fixed<N>` requires `N > 0`; `Fixed<0>` is invalid in every context, including fields and containers. Other size policies may produce zero value bytes; a `Value` codec must accept the empty representation when used with such input. The complete frame must occupy at least one wire byte. Matching policies with empty cases may pass structural validation; after parsing and applicable length and checksum checks, `process()` rejects a total consumed size of zero with `FrameInvalidSize`, resets its cursors, and skips the callback. Keep empty fields valid within a nonempty frame; do not add a generic runtime rejection of zero-length fields.
- `Field<ID, Enum<T, Policy, Cases...>>` supports all six size policies. Each `Case<Value, Bytes...>` maps a sequence to a value of exactly type `T`, which need not be a C++ enum. The case list must be nonempty, with unique values and wire representations. `Fixed<N>` requires each sequence to fit and matches zero padding through width `N`; padded duplicates are invalid. `Dynamic`, `Terminated`, and `ToRegionEnd` match value bytes exactly, excluding any local prefix or terminator. A complete field without a matching case returns `FieldInvalidEnum`.
- `ShortestMatch` and `LongestMatch` are exclusive to `Enum`. Entries are sorted by sequence length at compile time and examined in ascending or descending order, respectively. A mismatching prefix excludes a candidate; a matching but incomplete candidate returns `FrameNotReady`; a complete match consumes its sequence. No remaining candidate means `FieldInvalidEnum`. Shared prefixes and empty cases are allowed. `ShortestMatch` selects an empty case immediately; `LongestMatch` uses it only after longer candidates are excluded. The current input end does not exclude a longer candidate, and matching does not backtrack based on later fields.
- `codec::bin::IntegerLE<T>` and `codec::bin::IntegerBE<T>` support signed and unsigned 8/16/32/64-bit values. A field may use any compile-time width from one byte through `sizeof(T)`; decoding sign-extends signed values, and encoding rejects values that do not fit. `codec::bin::FloatLE<T>` and `codec::bin::FloatBE<T>` support only IEEE 754 `float` (binary32, four bytes) and `double` (binary64, eight bytes). Other floating formats need separate codecs. Every codec exposes `accepts_size(size)`. Known widths are checked at compile time by `Dynamic`, `Length`, `Checksum`, and `Value` with `Fixed<N>`; variable value widths are checked by the codec while parsing or encoding.
- The binary codecs explicitly select least-significant-byte-first (`LE`) or most-significant-byte-first (`BE`) input and output. The framing layer does not reorder bytes.
- `codec::ascii::Decimal<T>`, `codec::ascii::Hexadecimal<T, Prefix, LetterCase, ZeroPadding>`, and `codec::ascii::Binary<T, Prefix>` support signed and unsigned integers. `Decimal` places ASCII digits at the start of the field and writes `0x00` into any unused bytes; decoding accepts `0x00` only after the digits. Hexadecimal prefix policies are `None`, `Lower`, and `Upper`: `Lower` requires and writes `0x`, while `Upper` requires and writes `0X`. Hexadecimal letter case is independent of the prefix: `Lower` accepts lowercase digits and writes lowercase digits, `Upper` accepts uppercase digits and writes uppercase digits, and `Mixed` accepts both digit cases and writes lowercase digits. A signed hexadecimal value puts `-` before any prefix. With `ZeroPadding=true`, its digits fill exactly `2 * sizeof(T)` characters; padding follows the sign and prefix. With `ZeroPadding=false`, encoding uses the shortest digit sequence, including one digit for zero. Prefixed hexadecimal input is limited to 19 bytes, the maximum `-0x` plus 16 digits; longer input returns `CodecInvalidFormat` even if leading zeroes make the numeric value fit. Hexadecimal encoding writes only the representation and may leave extra output bytes untouched; decoding must receive a view of the representation itself. It rejects an output span shorter than the required representation. Binary supports `None`, `Lower`, and `Upper` prefix policies.
- `codec::ascii::Float<T, Format, Precision>` supports `float` and `double`. `Format` defaults to `std::chars_format::general` and may also be `fixed` or `scientific`; hexadecimal format is not supported yet. `Precision` defaults to 6, matching the omitted precision of `printf` for decimal `f`, `e`, and `g`; it follows the chosen `std::to_chars` format and may round. `Precision` must be nonnegative; `-1` is not supported. Encoding writes text at the start of the field, fills spare bytes with `0x00`, and rejects values that do not fit the supplied capacity. Decoding follows the selected `Format` through `std::from_chars` and accepts infinity or NaN. Decoding accepts `0x00` only after the text and rejects values outside the type range. NaN decoding does not promise to preserve NaN payload bits.
- Marker bytes inside payloads and other protocol-specific ambiguities are the schema author's responsibility. Do not reject these layouts by a generic compile-time rule.
- Compile-time framing rules live in `include/polyglot/schema/check/structure.hpp` as `check::validate_structure`. Known codec widths are constrained in the declaring policy or field type. Consumers such as `Parser` invoke structural validation during construction and expose the configuration result through `ok()` and `error()`.

## Bytes, Value, Enum, and protocol-specific layers

- The framing core treats `Field<ID, Bytes<Policy>>` as an opaque byte region. It determines its boundaries and exposes a view through `FrameData` in the parser callback; it does not interpret commands or parameters inside it.
- A protocol-specific layer may parse and serialize `Bytes` using the application's buffers. The core must not depend on a particular payload grammar or a specific external library.
- `Field<ID, Value<T, Policy, Codec>>` describes a decoded field in the frame, and `T` must match `Codec::ValueT`. IDs are unique among immediate `Field` members of a `Frame` or `Tuple`, regardless of element kind; nested scopes may reuse them. `From` and `To` refer to zero-based field positions, not IDs.
- Commands, categories, and parameters are outside the framing core. Discuss any protocol-specific layer separately before adding its types to this library.

## Recursive containers and split policies

- `Field<ID, Element>` attaches an ID by inheritance and exposes `ElementT`. `Tuple<SizePolicy, SplitPolicy, Fields...>` contains `Field` members; `List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>` repeats an unwrapped element description. Both may nest recursively and gain their own local name by being wrapped in `Field`.
- `List` uses `std::array<Element, MaxNum>` and `count`; `MaxNum` is capacity, `MinNum == MaxNum` requests an exact number, and omitted positions count. `Tuple` uses `std::tuple<Fields...>` in `elements`. `Bytes` retains spans; `Value` and `Enum` retain decoded values. No heap allocation, payload copying, or repeated decoding on access is required by this model.
- A missing position such as the middle member of `12,,34` stays unset; the application decides whether it is acceptable. A missing container and a present empty container are equivalent: a list has `count == 0`, a tuple has cleared members. Do not add a separate presence flag. Clear old results without destroying progress when resuming the same partial frame.
- `split::Implicit` uses each element's own extent; `split::Fixed<N>` assigns N bytes per element; `split::Delimited<Bytes...>` separates elements by a byte sequence. Size policies bound the container independently of its split policy. Nested `ToRegionEnd` refers to its parent's bounded region.
- `split::Quoted<SplitPolicy, Quotes...>` is an optional wrapper at one container level. `Quote<Marker, Escape = Sequence<>>` has identical opening/closing marker sequences and its own escape prefix; both are byte sequences. Empty escape means no escaping. `Escape + Marker` is content, not a boundary. Other quote kinds inside the active quote are ordinary content. Outer markers are excluded from the element view; raw escape bytes are retained.
- Parsing follows depth-first wire order. Delimited/quoted boundaries are found before processing the enclosed element; with `Implicit` the element reports its consumed extent. Policies are local, not globally inherited. Frame-level Length/Checksum ranges do not flatten nested members.
- Unresolved behavior is listed explicitly in docs/schema.md: count-driven boundaries, omitted-list minimum enforcement, edge separators, overlapping marker/escape rules, outer terminators, nested progress, exact access results, and writer normalization. Do not invent new defaults for these while implementing an unrelated change.

## Parsing and writing direction

- `Parser<Frame, Callback>` stores the frame and callback by value. Construct it with `Parser(frame, callback)`; template arguments can be deduced. The callback accepts `const FrameData<Frame>&`, checked by a static assertion showing the recommended `void(const polyglot::FrameData<Frame>&)` signature. Its return value is ignored.
- `process()` receives a view of accumulated application-owned bytes, parses one frame, and returns `std::expected<std::size_t, err::ID>` with its consumed byte count or an error. It invokes the callback exactly once after a successful parse and all applicable validations. Before delivery it saves the count and resets its cursors. Callback exceptions propagate; there is then no returned consumed count.
- `FrameNotReady` preserves parsing progress and does not invoke the callback. Until parsing completes or fails with another error, the application must retain the accumulated prefix unchanged at the same addresses and pass it again with newly appended bytes. Other parsing errors reset the cursors and skip delivery. Input recovery belongs to the application.
- `FrameData<Frame>` remains a non-owning view. Target access selects fields by local ID and list repetitions by runtime index, e.g. `data.get<RootID::Records>()[2].get<RecordID::Signal>()`. Exact getter return types and missing-value access are not finalized. Existing kind-specific and positional getters are legacy, not the target API. Successful callback delivery does not guarantee every leaf is populated: explicitly omitted positions remain unset.
- `Parser` is neither copyable nor movable because its data view refers to its own frame. Process data during the callback or retain application-owned copies as needed. Byte spans require stable underlying input; decoded references may change during subsequent parsing. Copying `FrameData` does not create a snapshot.
- `Parser` reads application-owned input without modifying or copying it and exposes `Bytes` as raw value bytes, excluding local size prefixes and terminators. The application or a protocol-specific layer interprets those bytes. Callers must check configuration validity through `ok()` before parsing; `process()` does not enforce that check.
- Add a separate writer/serializer using the same frame schema. It should accept raw bytes or allow the application to fill `Bytes` in a caller-owned mutable byte span, then report bytes written or an error. The application sends that span through its chosen transport. The exact API name and signature are not yet fixed.
- The writer must emit configured framing fields and compute length and checksum from their declared ranges. A field that precedes bytes it covers can be reserved in the output span and filled after those bytes have been written.
- Frame-field codecs decode from `std::span<const std::uint8_t>` into `std::expected<T, err::ID>` and encode from `T` into a caller-owned `std::span<std::uint8_t>`, returning `std::optional<err::ID>`. An empty optional means success. Keep byte slicing and field placement in the frame layer, not in individual codecs.
- The serialization API and input recovery policies still need design work. Do not present a tentative signature as an established contract.

## Verification

The `polyglot` CMake target is an interface library, so building it alone does not instantiate templates. Add representative uses to `tests/compile_check.cpp` when changing template behavior, then build and run `polyglot_tests` with CMake/CTest.

Before reviewing a codec, reread its current header and tests. Inspect the branches and boundary values before running tests. Test the intended behavior, including failures, exact buffer sizes, and spare capacity; do not change expected results merely to make tests pass. Report any failing test that reveals an unresolved codec defect.
