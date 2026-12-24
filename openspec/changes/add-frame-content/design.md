# Design

## Context

See `proposal.md` for the motivation and `specs/` for the rules. Three facts about the current code shape the approach:

- `Parser` walks the frame positions in order and records one offset per position. `Length` and `Checksum` ranges are read from these offsets.
- `traits::boundary<Index, Frame>` decides at compile time which `Length` or marker ends a field and how many bytes are reserved after it.
- Every element stores its own parsed value, and `FrameData` is a view over that storage.

## Goals / Non-Goals

**Goals:**

- A `Frame` without `Contents` compiles to the same parsing steps as now.
- The boundary logic stays in one place for frame fields and message fields.

**Non-Goals:**

- Preparing an API for the writer.
- Reducing the work of reparsing a partial frame.

## Example

```cpp
enum class Header { Command };
enum class ID { Roll, Pitch, Yaw, Raw };

using Command = Field<Header::Command, Value<std::uint8_t, size::Fixed<1>, U8>>;

using Attitude = Content<match::Equals<Header::Command, 108>, Field<ID::Roll, Angle>, Field<ID::Pitch, Angle>, Field<ID::Yaw, Angle>>;
using Unknown = Content<match::Always, Field<ID::Raw, Bytes<size::ToRegionEnd>>>;

using Msp = Frame<Start<'$', 'M', '>'>, Length<3, 3, 1, U8>, Command, Contents<Attitude, Unknown>, Checksum<std::uint8_t, 1, 1, 3, U8, xor8>>;

struct OnMessage
{
  void operator()(const FrameData<Msp, Attitude>& data) { use(data.get<ID::Roll>()); }
  void operator()(const FrameData<Msp, Unknown>& data) { log(data.get<Header::Command>(), data.get<ID::Raw>()); }
};

Parser parser{Msp{{}, {}, {}, {}, {}}, OnMessage{}};

parser.process(data);
```

## Decisions

### `Contents` is a frame member with its own storage

```cpp
template<concepts::IsContent... Messages>
  requires (sizeof...(Messages) > 0)
struct Contents
{
  std::variant<Messages...> active;
};
```

`Contents` keeps its value like every other member, and `Parser` still takes a frame and a callback. The alternatives were a frame template with a separate list of messages, which needs a second form of `Parser`, and a `std::tuple` of all messages, which reserves memory for every message at once.

`std::variant` is preferred to a `union`: it costs one index and handles construction. The parser calls `emplace` for every selection, so no value of an earlier frame remains. Before the first selection, the variant holds an empty first message that nothing reads.

### `Contents` stays one position in the parser

The loop over frame positions and `m_offsets` do not change. At the position of `Contents`, the parser selects a message and walks its fields with a local cursor:

```text
position:   0      1       2        3          4
          Start  Length  Command  Contents  Checksum
                                     |
                                     +-- select --> Roll --> Pitch --> Yaw
```

`Length` and `Checksum` therefore need no change, also for a message without fields. The alternative, expanding each message into a flat frame, would shift `From` and `To`, and a range over an empty message could not be expressed.

### One boundary rule for frame and message fields

`region()` takes the boundary as a template argument and the offset as a parameter, so both loops share it:

```cpp
template<traits::Boundary boundary>
std::expected<detail::Region, err::ID> region(ByteView data, std::size_t offset) const;
```

A new `traits::message_boundary<Index, Message, Frame>` applies the existing order: the covering `Length`, then the marker. Its reserved suffix is the rest of the message plus the frame fields after `Contents`. `wire_size` of `Contents` is never exact, so a `ToRegionEnd` field before it cannot reserve room for it.

### Match policies answer yes or no

`schema/policy/match.hpp` declares `Equals`, `All`, and `Always`. One overload per policy in `parser/` compares the parsed header, as the size and split policies already do:

```cpp
template<auto ID, auto Expected, typename Frame>
bool selects(const match::Equals<ID, Expected>&, const Frame& frame) { return *traits::field<ID>(frame).value == Expected; }
```

A key always has a value here, because every field before `Contents` has been parsed.

### The header alone identifies a message

Receive-only and request-response applications make the same `process()` call. A device parses one direction, so its `Contents` lists either requests or responses, and a header field tells them apart. Whether a message answers the current request is decided in the callback.

A call that names the expected messages was built and removed. Repeated keys are rejected, so such a list could only turn an unexpected message into `ContentUnknown`.

### Delivery uses `std::visit`

The fields after `Contents` and the checksum are handled after the selection, by code that is shared by all messages. The active type is recovered at the end:

```cpp
std::visit([&]<typename Message>(const Message& message) { std::invoke(m_callback, FrameData<Frame, Message>{m_frame, message}); }, contents.active);
```

The alternative, parsing the rest of the frame inside each selected branch, would repeat that code for every message.

### `FrameData` gets an optional message parameter

The primary template becomes `FrameData<Container, Message = void>` and keeps its present behavior, so existing callbacks and deduction still work. A partial specialization for a frame and a message looks up an ID in the message, then in the frame. The schema excludes an ID that occurs in both.

### Where each check lives

| Check | Place |
| :--- | :--- |
| Empty `Contents`, unreachable messages | declaration of `Contents` |
| Missing policy, members that are not `Field`, duplicate IDs in a message | declaration of `Content` |
| Empty `All`, repeated field in `All` | declaration of `All` |
| Position and count of `Contents`, keys, IDs shared with the frame, possibly empty frame | `check::validate_structure` |
| Boundaries, scanned sequences, and `Length` capacity for each message | `check::validate_structure` |

The scan check covers message fields and the frame fields after `Contents` together, because a marker search that starts in a message passes over both.

### Internal types named `Content` are renamed

`detail::Content` in the parser becomes `detail::Extent`, and `traits::Content` becomes `traits::ContentSize`. Otherwise both hide the new public `polyglot::Content` in their namespaces.

### `ContentUnknown` is appended to `err::ID`

The values of the existing errors do not change.

## Risks / Trade-offs

- **Memory:** `Contents` is as large as its largest message plus an index. One message with a large `List` determines the size of the parser → choose `MaxNum` with that in mind. Nothing is added to the stack.
- **Repeated work on partial input:** each call selects and constructs the message again, including clearing its lists. This matches the existing reparsing from the first byte.
- **Flash:** the field loop is instantiated once per message, and `std::visit` adds a dispatch. The rest of the parser is shared.
- **A corrupted key returns `ContentUnknown`, not `ChecksumInvalid`** → the checksum may not have arrived yet, and in both cases the application resynchronizes.
- **`emplace` discards codec objects of a message.** A codec configured through its object would lose its settings → all library codecs are stateless; a custom one must take its settings as template parameters.
- **Concurrency:** unchanged. A parser serves one caller at a time.
