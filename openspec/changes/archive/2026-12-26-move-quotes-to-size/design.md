# Design

## Context

See `proposal.md` for the motivation and `specs/` for the rules. The work on text and codecs is already in the code, and its decisions are recorded here too. Three facts about the parser shape the rest:

- Before this change, `find_extent()` already found the end of a field for every size policy. It also handled input that has not arrived yet.
- A container first takes its whole content, by searching raw bytes for its terminator or for the marker behind it, and splits it afterwards. The search does not know what the bytes mean, so it stops at a terminator inside quotes or inside a binary record.
- `find_enclosure()` works only on complete content for the same reason.

## Goals / Non-Goals

**Goals:**

- One place in the parser that knows enclosures.
- One rule for the end of every element, at every depth.
- Every use of `split::quoted` in `delimited` content and in slots stays possible.
- No new state between calls and no buffers in the library.

**Non-Goals:**

- Escapes outside enclosures, as in `a\,b`.
- Enclosures that nest without escapes.

## Examples

```cpp
using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;

using name = field<id::name, value<std::string_view, size::quoted<double_quote>, text>>;
using code = field<id::code, value<std::uint16_t, size::quotable<double_quote>, decimal>>;

using greeting = frame<name, stop<'\r', '\n'>>;                                           // "my home"\r\n
using row = tuple<size::terminated<'\n'>, split::delimited<','>, name, code>;             // "my home",42\n or "my home","42"\n
using items = list<bytes<size::to_region_end>, 0, 8, size::quoted<double_quote>, split::delimited<','>>;   // "1,2,3"

using key = field<id::key, value<std::string_view, size::to_region_end, text>>;
using argument = field<id::argument, value<std::string_view, size::quotable<double_quote>, text>>;
using pair = tuple<size::to_region_end, split::delimited<'='>, key, argument>;
using pairs = list<pair, 0, 8, size::terminated<'\n'>, split::delimited<';'>>;              // a="x;y";b=1\n
```

In the last example, the list tells each pair that `;` and `\n` may end it. The pair adds its own `=` for its members:

| Element | Ends at | Result |
| :-- | :-- | :-- |
| `key` | the first of `=`, `;`, `\n` | `a` |
| `argument` | its closing marker | `x;y`, and the `;` inside is content |
| `pair` | `;` stands after its last member | two positions |
| `pairs` | `\n` stands after its last element | two pairs |

| Before | After |
| :-- | :-- |
| `split::quoted<split::delimited<','>, q>` | `split::delimited<','>`, and `size::quotable<q>` in the elements |
| `split::quoted<split::fixed<N>, q>` | `split::fixed<N>`, and `size::quotable<q>` in the elements |
| `split::quoted<split::implicit, q>` | `split::implicit`, and `size::quoted<q>` in the elements |

An optional enclosure in implicit content is possible only where `to_region_end` is, thus before members of known width. Several such members in a row have no end when their enclosures are missing.

## Decisions

### An enclosure is a size policy

An enclosure answers the same question as a terminator: where does this element end? As a size policy it works for a field, a member, and a container, and each member of a tuple decides for itself.

`quoted` finds its own end, like `terminated`. `quotable` needs an end from its surroundings, like `to_region_end`, because its enclosure may be missing. The two names keep this difference visible.

Three alternatives were rejected:

- Quotes for all members of a container at once would be a second way to say the same, and would need a rule for members that declare their own.
- `quoted<Size, Quotes...>` with a policy for the missing enclosure gives `Size` two tasks: it ends the plain element and checks the interior.
- `either<quoted<Quotes...>, Size>` looks like a general choice between policies, although only an enclosure can be recognized by its first bytes.

### An element finds its own end

A container no longer cuts its content before it parses it. It passes down the sequences that may end an element, and an element that needs them searches for the first one:

```cpp
struct ending
{
  byte_view     sequence{};
  std::size_t   reserved = 0;         // reserved bytes of the reader that stand behind the sequence
  const ending* outer    = nullptr;   // ending of the container further out
};
```

| Size of the container | Endings for its elements |
| :-- | :-- |
| `fixed`, `dynamic`, `quoted` | none, the content is complete |
| `terminated<T>` | `T` |
| `to_region_end` | those of the container |
| `quotable` | none if enclosed, otherwise those of the container |

`delimited` adds its separator. The marker behind a field of a frame is an ending as well, so frames and containers share one rule. The chain lives on the stack of the call and is not kept.

An implicit tuple reserves the members after a `to_region_end` one. The reader of an element counts these bytes over all levels, and an ending stands at a position if its sequence follows them. A separator is added further in than the bytes that are reserved behind it, so it remembers how many of them do not stand before it.

After an element, a container tests its outer endings first, then its separator. With equal sequences, the outer one must win, because the other order would leave the outer container without an end.

Alternatives that were rejected:

- Cutting the content first, but skipping enclosures in that search, needs the quotes of all elements further in, also of elements that are not there.
- Cutting at the separator first and asking the size policy only for quotes keeps three layers that decide where an element ends.

### A reader moves, and the policies decide

The parser has one class, `reader`. It holds the input of one element, its position there, and what may end the element: the known end, the reserved bytes, and the chain of endings. It takes bytes, tells what stands at its position, and makes readers with other limits. It knows nothing about the elements of a schema.

Overloads for the policies decide what to read:

```cpp
template<typename Element>
std::optional<err::id> process(reader& input, Element& element)
{
  clear(element);

  return parse_sized(input, element.policy_size, element);   // one overload for each size policy
}
```

Each `parse_sized()` is a whole: it finds the content, lets `parse_content()` parse it, and moves the input behind the element, with its prefix, terminator, or markers:

| Size policy | Reader of the content |
| :-- | :-- |
| `fixed`, `dynamic`, `matched`, `quoted` | exactly the content, complete |
| `terminated` | the rest of the input, and its terminator may end it |
| `to_region_end` | the input as it is, with the endings from outside |
| `quotable` | as `quoted` with an opening marker, otherwise as `to_region_end` |

`parse_content()` has one overload for elements without a split policy, one for a tuple, one for a list, and one for a message. Fields and containers therefore share one `process()`, and no function returns a size that its caller must add up.

Two alternatives were rejected:

- Structures with the limits and free functions that search them. Every level then counts its own bytes, and the rules are spread over the callers.
- A reader that also knows the policies. It would only move the overloads into the class.

The fields of a message stand next to each other, so `parse_members()` parses them like the members of an implicit tuple. `parser::process()` therefore walks only the fields of the frame: it selects the message, makes the reader of each field, parses it, and checks the length and the checksum. The offsets of the fields and all readers live as long as the call. The reader of a message already leaves out the fields behind it, so a length without room for them is an error before the message is parsed.

A missing terminator is reported before the errors of a value. A container reports the errors of its elements first, because only they tell where its terminator is due.

Only the overloads for enclosures call `set_quote()`, for fields and containers alike.

### One order for all delimited positions

`parse_position()` has no branches for size policies:

1. An opening marker of the element stands here: parse the element.
2. An end or the separator stands here: the position is omitted.
3. Otherwise parse the element.
4. The end, then the separator, must follow.

The opening marker may also be the one of a first member, if nothing stands before the members of a nested container. `traits::openings<Element>` lists the markers of the element and of its first members.

A container also tests for an opening marker before it looks for its own end, both where the next element starts and directly behind its separator. This matters when bytes are reserved before that end: `ends()` then looks some bytes ahead, and may land inside the enclosure. A checksum that looks like a separator and an opening marker is read as an enclosure in return. Like a lost closing marker, this makes the parser wait, while the other order would deliver wrong values as a success.

`matched` takes the longest case here too. With the cases `A` and `A,B`, the content `A,B` is therefore the second case and not two positions.

### One function knows what stands at a position

A container asks the same question before, between, and behind its positions. `reader::find_place()` answers it, and is the only place that knows the order of the tests:

```cpp
enum class place { content, separator, end };

std::expected<place, err::id> find_place(byte_view separator, sequence_view here, sequence_view behind) const;
```

1. The separator and one of the markers `behind` it stand: separator.
2. One of the markers `here` stands: content.
3. An outer end stands, behind the reserved bytes: end.
4. The separator stands: separator.
5. Otherwise: content.

The callers differ only in the markers that are possible at their place:

| Place | `here` | `behind` |
| :-- | :-- | :-- |
| Start of the content | first element | second element, under `delimited` |
| Start of a `delimited` position | its element | none |
| Behind a `delimited` position | none | next element |
| Behind an `implicit` or `fixed` position | next element | none |

Behind the last member of a tuple and in a full list, there is no next element, so none of its markers are tested there. A checksum behind the list may then start like an enclosure. Only the start of the content has both kinds, and both mean that it is not empty. For an element in a `delimited` position, the separator is one of its ends.

The markers come from `traits::openings<Element>`, a constant array that the schema checks use as well, so both follow the first members in the same way.

`find_longest()` is shared too: it finds the longest opening marker, or the longest `matched` case, at the position. The search for the first end ahead stays separate, because a sequence that starts inside the reserved bytes is an error there. So does the search for a closing marker, because only it knows escapes.

A simpler rule was rejected: to cut a container before reserved bytes at the first occurrence of its end. It needs neither the test for opening markers nor `reserved` in an `ending`, but schemas and frames that are valid now would be lost, such as quoted elements or fixed records before a checksum.

### Incomplete input

A container whose end is known still waits for its whole content. All others are parsed as bytes arrive, which has three consequences:

- An ending is decided only when its bytes and the reserved ones before it have arrived. After `a\r`, the endings `\r` and `\r\n` need one more byte.
- A closing marker is final only if no escape can start at the same byte. With the marker and the escape `"`, the byte after a `"` decides, so the search waits for it unless the region ends there.
- An error in an element is reported before the end of the container has arrived.

### Checks

- `quoted` and `quotable` are never an exact width. Their largest and smallest wire sizes include the markers.
- `quotable` is checked like `to_region_end` for its independent end, its place in implicit content, and the boundary of a root field.
- Inside an enclosure, an `enumeration` matches a case exactly, as under `to_region_end`.
- Conflicts are checked along the same chain that the parser passes down, with `reserved`. It stops at containers with a known end and at `quotable` ones, because an enclosure can hide the conflict.
- Terminators of elements no longer take part, so lists of zero-terminated strings that end with an empty one become valid.
- The checks for the start of a position follow the first members of nested containers. Those for opening markers use the same `traits::openings` as the parser.
- An end must not start with the separator and an opening marker, because the parser reads these bytes as another element.
- A separator conflicts only if an outer end stands at or before its first byte. `\r\n` inside a container terminated by `\n` is therefore valid.

### `get` removes the escapes into a buffer of the application

```cpp
template<auto Id>
std::expected<std::string_view, err::id> get(std::span<char> output) const;
```

The parser gives every codec the interior of an enclosure, so codecs know nothing about quotes. What is left in a text are its escapes, and `get` removes them while it copies the text. `get` without a buffer does not compile for a text, so an application cannot read the escapes by mistake.

The interior does not show which quote enclosed it, and `a\\b` means different texts with and without one. A `value` of type `std::string_view` therefore keeps a pointer to its quote, or null. Every quote has one static description, so the pointer is always valid.

After the interior of an enclosure is parsed, `set_quote()` visits the element and its descendants, like `clear()`, and gives the quote to every text without one. Inner enclosures are parsed first, so they win. `clear()` removes the quote of an earlier frame.

The rule is the same for every text, also outside enclosures. Otherwise the views would have to know at compile time whether any container around them may be enclosed.

`get` and `reader::take_enclosure()` share `escaped_width()`, so both agree on where an escape belongs.

Other solutions were rejected:

- A value that keeps its markers needs no stored number, but the application sees them, and codecs need a flag that says who keeps them.
- The number of the quote in the container takes one byte for each position, but every view must then hand the quote to the views inside it.
- A view type that skips the escapes is one more text type for the application to learn.
- A buffer in the codec takes memory for the longest text in every list element.
- Unescaping inside the input breaks the checksum and the reparsing after `frame_not_ready`.
- A separate codec for enclosed text compiles in the wrong place without a warning.

The writer will work the same way from the other side: the codec writes plain characters, and the size policy adds markers and escapes.

### A quote names its closing marker

```cpp
template<typename Open, typename Close, typename Escape = sequence<>>
struct quote;
```

Formats such as `[a,b]` cannot be described with one marker. `Close` has no default, so the order of the parameters is the order on the wire. Inside an enclosure only `Close` and `Escape` have a meaning, so an opening marker in the text needs no escape. Counting nested markers was rejected, because an escape already covers a closing marker inside the text.

### The doubled escape is one more branch in the search for a closing marker

`Escape + Escape` is tested before `Escape + Close`. If the escape equals the marker, both tests mean the same bytes and nothing changes.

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

### `elib` is removed

Nothing includes it, and codecs cover what its stream would do. The minimum CMake version returns to 3.24.

## Risks / Trade-offs

- **Longer schemas:** a tuple whose members are all quotable repeats the policy → one alias for it.
- **No fixed interior:** `bytes` in quotes accept an interior of any size. A codec still checks its own width.
- **Damage reaches further:** a lost closing marker, a wrong prefix, or a missing byte of a `fixed` element can take separators and terminators as content, and with them the following rows. The parser then waits until the end arrives or the application's buffer is full. This is a deliberate choice: if a terminator or `stop` always won, it could not occur in any payload, not even in quotes. The author of a schema decides by the size of each element. A row of plain `to_region_end` elements still ends at its first terminator, and only elements that are declared to hold any byte can take it.
- **Binary content that starts with a separator or an end:** such a position is still read as omitted or as the end, for example the prefix `2C` in a comma-delimited list, or a record that starts with `00` in a list terminated by `00`.
- **An end behind reserved bytes:** the test looks past bytes whose meaning it does not know, so content that holds the end at exactly that distance is cut off, and the frame is still delivered. Enclosures are safe from this only where they open at the tested position. In `a,"x\ny"1234\n` with a four-byte checksum, the newline stands four bytes behind `a`, so the list is empty. Skipping every enclosure ahead would need the separators and quotes of all elements further in, and fixed records have none. A frame whose content may hold its stop needs a `length`.
- **Terminator that starts an opening marker:** after a list of `<<a>` terminated by `<`, one more byte decides whether another enclosure opens, so the frame waits for it.
- **Doubled markers side by side:** with `""` as the escape, `"ab""cd"` is always one element. Implicit neighbours need another escape, or a separator.
- **A field that ends with its doubled marker** at the end of a frame waits for one more byte.
- **Fixed members behind an open end:** the search for an end also passes over the members reserved behind a `to_region_end` element. If such a member always contains the end, for example as a nested terminator, no input is valid, and the schema is still accepted.
- **Performance:** each `to_region_end` element compares every byte with all sequences that may end it, one for each level. In return, the content of a container is no longer searched as a whole first. Containers without a known end are parsed again on every call, like the rest of a frame.
- **Stack:** one `ending` for each level of nesting.
- **A copy of every text**, also of one without escapes → the application chooses the size of the buffer, and the copy stays valid after the callback. `bytes` gives the raw bytes without a copy.
- **Memory:** every text stores one pointer. Nothing else grows.
- **Enclosures at two levels:** in `"'a\"b',c"` the inner quote applies to the first element, and the escape of the outer one stays.
- **Partial markers:** a text that ends with the first bytes of a multi-byte marker, such as `a#` before `##`, closes its enclosure early. A writer must check this.
- **Concurrency:** unchanged. A parser serves one caller at a time.
