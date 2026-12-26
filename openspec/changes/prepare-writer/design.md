# Design

## Context

See `proposal.md` for the motivation and `specs/` for the rules. Three facts about the current code shape the approach:

- A codec object is a member of its element, so the parser can prepare it before `decode` runs.
- `find_enclosure` knows which quote is open, but the codec runs later and possibly deeper, for example in a list inside the enclosure.
- `process()` clears an element at every depth before parsing it.

## Goals / Non-Goals

**Goals:**

- No memory beyond the values that elements store now.
- One output contract for every codec, whichever size policy its field has.
- No new parameter in the `parse_content` overloads.
- A schema without `escaped_text` compiles to the same parsing steps as now.

**Non-Goals:**

- Deciding the interface or the storage of the writer.
- Undoing the escapes of outer enclosures: only the innermost one applies.

## Example

```cpp
enum class message { login, status };

using quote = split::quote<split::sequence<'"'>, split::sequence<'\\'>>;
using escaped = codec::ascii::escaped_text;
using name = field<id::name, value<escaped::value_type, size::to_region_end, escaped>>;
using code = field<id::code, value<std::uint16_t, size::to_region_end, codec::ascii::decimal<std::uint16_t, 4>>>;

using login = content<message::login, match::equals<id::key, key::login>, field<id::row, tuple<size::to_region_end, split::quoted<split::delimited<','>, quote>, name, code>>>;
```

```text
"my \"home\"",0042   -->   name = my "home",  code = 42,  data.id = message::login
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

### The value of `escaped_text` is a view

```cpp
class escaped_view
{
public:
  constexpr escaped_view(std::string_view text);   // A plain text: nothing to unescape.

  constexpr iterator begin() const;
  constexpr iterator end() const;

  constexpr std::expected<std::string_view, err::id> copy_to(std::span<char> output) const;

private:
  std::string_view           m_text;            // The received bytes, escapes included.
  const codec::active_quote* m_quote = nullptr; // The quote whose escapes they contain.
};
```

The iterator skips the escapes, and comparison, `copy_to`, and `encode` all read the text through it. A received text can therefore be encoded for any quote, and a plain text needs no other type.

Three alternatives were rejected. A buffer in the codec takes memory for the longest text in every list element. Unescaping inside the input breaks the checksum and the reparsing after `frame_not_ready`. A `std::string_view` that keeps the escapes leaves the work to every application.

### The codec keeps the active quote

```cpp
namespace polyglot::codec
{
  struct active_quote
  {
    std::span<const std::uint8_t> marker;
    std::span<const std::uint8_t> escape;
  };
}

struct escaped_text
{
  using value_type = escaped_view;

  const active_quote* quote = nullptr;
};
```

Every `split::quote` provides one static `active_quote`, so a pointer to it is always valid.

`detail::set_quote(element, quote)` visits an element and its descendants, like `clear`, and assigns the quote to every codec that has a `quote` member. The parser calls it in two places:

1. For each frame or message field before it is parsed, with a null pointer. This removes the quote of an earlier frame.
2. In the `quoted` overload of `parse_position`, after an enclosure is found and before its interior is parsed.

Parsing goes from the outside in, so an inner enclosure replaces the quote of an outer one. `clear` cannot do the first step, because it runs again at every depth and would erase the quote.

Two alternatives were rejected. A quote in the type of the codec repeats the schema and fails when a container accepts several quotes. A quote parameter of `parse_content` would be ignored by almost every overload.

The visit is compiled only for elements that contain such a codec. A custom codec can use the same member.

### A quote names its closing marker

```cpp
template<typename Open, typename Close, typename Escape = sequence<>>
struct quote;
```

Formats such as `[a,b]` cannot be described with one marker. `Close` has no default, so the order of the parameters is the order on the wire. Inside an enclosure only `Close` and `Escape` have a meaning, so an opening marker in the text needs no escape. Counting nested markers was rejected, because an escape already covers a closing marker inside the text.

### The doubled escape is one more branch in `find_enclosure`

`Escape + Escape` is tested before `Escape + Marker`, and `escaped_text` decodes in the same order, so both agree on where an escape belongs. If the escape equals the marker, both tests mean the same bytes and nothing changes.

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

- **Memory:** an `escaped_text` element stores two pointers more than a `text` element: one in the codec and one in the view.
- **The value is not a `std::string_view`** → `copy_to` gives one where contiguous text is needed, and `text` remains for fields without escapes.
- **Repeated work:** every pass over the view tests for escapes again. A text that is read often should be copied once.
- **Time:** an enclosure around a list visits all `MaxNum` elements to set the quote. The parser already clears them all in the same way.
- **`data.id` in a constant expression** may need `std::remove_cvref_t<decltype(data)>::id` on compilers that do not accept a member read through a reference.
- **Partial markers:** a text that ends with the first bytes of a multi-byte marker, such as `a#` before `##`, closes its enclosure early. The codec does not see the closing marker → the writer must check this.
- **Concurrency:** unchanged. A parser serves one caller at a time.
