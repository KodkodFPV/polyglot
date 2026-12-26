# Design

## Context

See `proposal.md` for the motivation and `specs/` for the rules. Three facts about the current code shape the approach:

- A codec sees only value bytes, so it cannot know which quote encloses them.
- `process()` clears an element at every depth before parsing it.
- An escape stands in the middle of a text, so a text without escapes is not a contiguous part of the input.

## Goals / Non-Goals

**Goals:**

- No text buffers in the library.
- One output contract for every codec, whichever size policy its field has.
- No new parameter in the `parse_content` overloads.
- A schema without `text` compiles to the same parsing steps as now.

**Non-Goals:**

- Deciding the interface or the storage of the writer.
- Undoing several enclosures around one text: only the innermost one applies.

## Example

```cpp
enum class message { login, status };

using quote = split::quote<split::sequence<'"'>, split::sequence<'"'>, split::sequence<'\\'>>;
using text = codec::ascii::text;
using name = field<id::name, value<std::string_view, size::to_region_end, text>>;
using code = field<id::code, value<std::uint16_t, size::to_region_end, codec::ascii::decimal<std::uint16_t, 4>>>;

using login = content<message::login, match::equals<id::key, key::login>, field<id::row, tuple<size::to_region_end, split::quoted<split::delimited<','>, quote>, name, code>>>;
```

```text
"my \"home\"",0042   -->   name = my "home",  code = 42,  data.id = message::login
```

```cpp
const auto row = data.get<id::row>();

row.get<id::name>(buffer); // my "home"
row.get<id::code>();       // 42
```

## Decisions

### `encode` writes at the start of a larger output

```cpp
template<typename Codec, typename Element>
concept codec_value = std::same_as<typename Codec::value_type, Element> && requires(const Codec& codec, Element value, std::span<const std::uint8_t> input, std::span<std::uint8_t> output)
{
  { codec.decode(input) } -> std::same_as<std::expected<Element, err::id>>;
  { codec.encode(value, output) } -> std::same_as<std::expected<std::size_t, err::id>>;
};
```

The caller passes the room that is left and moves on by the result. Filling a fixed field is a matter of the size policy, so it leaves the codecs. The alternative, a separate function that measures a value first, would format every number twice.

The binary codecs still take their width from the output, because a schema may ask for a 32-bit integer in three bytes. Without a fixed width, the caller reads `encoded_size` and passes exactly that many bytes. Otherwise an integer could shrink silently to fit the last bytes of a buffer.

### One helper applies `Width`

`codec/ascii_zeros.hpp` inserts the zeros after the sign and prefix of a written number. The four ASCII number codecs share it. `Width` counts bytes rather than digits, as in `printf`, so positive and negative numbers have the same width.

`accepts_size` returns false below `Width`, or below the prefix and one digit. The existing check of fixed fields and slots then rejects a schema whose field is too narrow, without a new rule.

### `hexadecimal` decodes without a buffer

It parses the digits as an unsigned magnitude and applies the sign afterwards. This removes the 19-byte copy and with it the limit on leading zeros.

### `get` removes the escapes into a buffer of the application

```cpp
template<auto Id>
std::expected<std::string_view, err::id> get(std::span<char> output) const;
```

The parser gives every codec the interior of an enclosure, so codecs know nothing about quotes. What is left in a text are its escapes, and `get` removes them while it copies the text. `get` without a buffer does not compile for a text, so an application cannot read the escapes by mistake.

The interior does not show which quote enclosed it, and `a\\b` means different texts with and without one. A `value` of type `std::string_view` therefore keeps a pointer to its quote, or null. Every `split::quote` has one static description, so the pointer is always valid.

After the interior of an enclosure is parsed, `set_quote()` visits the element and its descendants, like `clear()`, and gives the quote to every text without one. Inner enclosures are parsed first, so they win. `clear()` removes the quote of an earlier frame.

The rule is the same for every text, also outside enclosures. Otherwise the views would have to know at compile time whether any container around them has a `quoted` split.

`get` and `find_enclosure` share `escaped_width()`, so both agree on where an escape belongs.

Other solutions were rejected:

- A value that keeps its markers needs no stored number, but the application sees them, and codecs need a flag that says who keeps them.
- The number of the quote in the container takes one byte for each position, but every view must then hand the quote to the views inside it.
- A view type that skips the escapes is one more text type for the application to learn.
- A buffer in the codec takes memory for the longest text in every list element.
- Unescaping inside the input breaks the checksum and the reparsing after `frame_not_ready`.
- A separate codec for enclosed text compiles in the wrong place without a warning.

The writer will work the same way from the other side: the codec writes plain characters, and the container adds markers and escapes.

### A quote names its closing marker

```cpp
template<typename Open, typename Close, typename Escape = sequence<>>
struct quote;
```

Formats such as `[a,b]` cannot be described with one marker. `Close` has no default, so the order of the parameters is the order on the wire. Inside an enclosure only `Close` and `Escape` have a meaning, so an opening marker in the text needs no escape. Counting nested markers was rejected, because an escape already covers a closing marker inside the text.

### The doubled escape is one more branch in `find_enclosure`

`Escape + Escape` is tested before `Escape + Close`. If the escape equals the marker, both tests mean the same bytes and nothing changes.

### `content` starts with its ID

```cpp
template<auto Id, concepts::match_policy MatchPolicy, concepts::is_field... Fields>
struct content
{
  static constexpr auto id = Id;
};
```

This is the form of `field<Id, Element>`. `contents` checks that the IDs have one type and are unique, because that needs no knowledge of the frame. `frame_data<Frame, Message>` publishes the ID as a static member, and `process()` still returns only the byte count.

### `elib` is removed

Nothing includes it, and codecs cover what its stream would do. The minimum CMake version returns to 3.24.

## Risks / Trade-offs

- **A copy of every text**, also of one without escapes → the application chooses the size of the buffer, and the copy stays valid after the callback. `bytes` gives the raw bytes without a copy.
- **Memory:** every text stores one pointer.
- **Time:** an enclosure around a container visits its elements once more to set the quote.
- **Nested enclosures:** in `"'a\"b',c"` the inner quote applies to the first element, and the escape of the outer one stays.
- **`data.id` in a constant expression** may need `std::remove_cvref_t<decltype(data)>::id` on compilers that do not accept a member read through a reference.
- **Partial markers:** a text that ends with the first bytes of a multi-byte marker, such as `a#` before `##`, closes its enclosure early. The writer must check this.
- **Concurrency:** unchanged. A parser serves one caller at a time.
