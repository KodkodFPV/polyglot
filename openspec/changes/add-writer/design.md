# Design

## Context

See `proposal.md` for the motivation and `specs/` for the behavior. The writer can use what the schema already has:

| Part | What it gives the writer |
| :-- | :-- |
| `Element::encode`, `size::dynamic::encode` | the bytes of one value, marker, `length`, `checksum`, or prefix, or an error |
| `checksum::calculate` | the value for the bytes in the range |
| `check::member_width`, `check::content_width` | the width of a member, if the schema fixes it |
| `traits::position_id`, `traits::position_length`, ... | where a field stands |

Missing are the order of the fields, the bytes between them, and a way for the application to give its values.

## Goals / Non-Goals

**Goals:**

- One pass: a value goes from the application straight into the output. Nothing is stored in between.
- A forgotten field is an error of the compiler.
- The same knowledge as the parser: no second list of field kinds, widths, or error rules.

**Non-Goals:**

- A guarantee that the parser reads back what was written. `Values are not searched` in the spec says who is responsible.
- The speed of a hand-written function.

## Decisions

### One call gives all fields

```cpp
auto fill = [&](auto& data)
{
  return data.fill(set<id::name, brackets>(name), set<id::point>(set<id::y>(2), set<id::x>(1)), set<id::numbers>(append_numbers));
};
```

`set` returns the ID, the quotes, and references to its arguments:

```cpp
template<auto Id, typename Quote, typename... Values>
struct given_field
{
  static constexpr auto id = Id;
  using quote_type = Quote;

  std::tuple<Values...> values;
};
```

`fill` knows all IDs at once, so it can test them with a `static_assert`. It then walks through the schema, and takes for each field the argument with its ID. The application may therefore use any order, while the bytes are written from the first to the last.

- The references are valid until the end of the full expression, which is the call of `fill`. A result of `set` that arrives as an lvalue is rejected, because its value may be gone.
- Lists are the exception, because their length is known only at run time. A list takes a function, which is called when its turn comes, and which writes with `append`.

Alternatives that were rejected:

- A storage like that of the parser, filled first and written afterwards. It needs memory for `MaxNum` elements of each list, and the values must outlive the callback.
- One `set` call for each field, without storage. The calls must follow the schema, and a forgotten one is found only at run time.
- A chain of `set` calls whose type states the next field. The compiler finds a forgotten field, but the callback must return the end of the chain, the order is fixed, and an error gives long messages.

### One `output` for the whole frame

```cpp
class output
{
public:
  template<typename Encode> void write(Encode encode);                        // at the position, and moves on
  void skip(std::size_t count);                                               // leaves room
  template<typename Encode> void patch(std::size_t position, Encode encode);  // fills it later
  void fail(err::id error);                                                   // keeps the first one
```

`write` hands the free bytes to an `encode` and moves on by its result. The class knows nothing about the schema.

- **The first error stays in `output`**, and nothing is written after it. The functions of the application return nothing, so `append` could only report an error that they would have to pass on. The writer reads it once, at the end.
- **Room is left for a prefix, `length`, and `checksum`**, because their values follow from later bytes. Their widths are fixed. First every prefix is filled, when its element ends, then `length`, then `checksum`, which may cover all of them.

Alternative that was rejected: measuring the frame first and writing it in a second pass. Each function for a list would run twice, and would have to append the same elements both times.

### Widths at compile time

The width of an element is a template parameter, calculated with the functions that the schema check uses. If it is known, a `to_region_end` value is written as the same `value` with the policy `size::fixed<Width>`:

```cpp
result.write([&](std::span<std::uint8_t> room) { return value<T, size::fixed<Width>, Codec>::encode(converted, room); });
```

The field fills itself, a binary codec gets the right width, and the writer calls no codec. A prefix, a terminator, or quotes show where a value ends, so a text or a decimal keeps its own width there. A codec with an `encoded_size` always writes that many bytes and could not fit such a slot at all, so it gets the width that is left. Named quotes can leave a width that the codec cannot write, because the schema only promises that one of its quotes fits. The value then keeps its own width, and the test of the slot reports it.

A `list_builder` finds the width of its elements in the type of the list. There is one case where it cannot: an implicit list with `MaxNum` 1 in a region of a known width gives this width to its only element. `list_builder` has a second template parameter for it, which has another value than its default only here.

Alternative that was rejected: a width at run time. `value::encode` takes the width of a binary number from its type, so the writer would have to call the codec itself.

### Escapes are added in place

A text is first written by its `encode`, which also tests its characters. If it holds something to escape, it is moved to the end of the room that it needs, and copied back to the front with the escapes. The target never passes the source, so this needs no second buffer. A fixed width is filled with zeros after that, because escapes belong to the content.

`output` keeps a pointer to the innermost open quotes, because a text in an enclosed list needs those of the list. `write_element` sets it at the opening marker and restores it behind the closing one.

Alternative that was rejected: writing character by character. The codec would have to know quotes, or be called for each character.

### Quotes are named and never chosen

`set<Id, Quote>` takes a type from the schema, so the choice costs nothing at run time. Alternatives that were rejected:

- The writer takes the first quotes that do not occur in the text. The application could not foresee the frame, and each text would be searched.
- The first quotes of the schema are the default. A reader of the callback could not see that there are any.

The writer has the value of a key, but not its quotes. The callback names them with `set<Id, Quote>()`, and `fill` joins both.

### The message is a template parameter

`process<Message>(output)` names the message by its type. The callback gets `frame_builder<Frame, Message>`, whose `fill` expects the fields of the header and of the message. A field that the match policy names has its value in the type of the policy. `fill` writes it from there and rejects another value for it.

Alternative that was rejected: a `fill<Message>` inside the callback. Whoever calls `process` knows which message to send, and would have to pass this on to the callback at run time.

### The callback returns the frame

```cpp
polyglot::writer writer{row_frame{}, [&](auto& data) { return data.fill(set<id::code>(42), set<id::numbers>(values)); }};
```

`fill` creates the `output`, writes everything, and returns the frame or the first error. The callback passes this on, and `process` does the same. Nobody has to find out afterwards whether the frame is complete: a callback that forgets `fill` or its result does not compile, and one that cannot give the values returns an error itself.

The callbacks of an application throw no exceptions, so nothing can stop `fill` in the middle.

Alternatives that were rejected:

- `output` lives as long as the call of `process`, and counts the parts that are started but not finished. This also covers exceptions, but every `append` has to keep the count.
- `fill` returns nothing and records its result, and `process` returns `field_omitted` if there is none. A forgotten `fill` is then found only at run time.
- The callback returns an error type of the application. The writer would have to convert its own errors to it.
- A function `write<Frame>(output, set...)` without a callback. Each message of a frame has other fields, so one writer needs a callback for each of them.

### Files

| File | Contents |
| :-- | :-- |
| `writer.hpp` | `writer`; `frame_builder`: the fields of the frame, the message and its key, `length`, `checksum` |
| `writer/given.hpp` | what the application gives: `set`, the checks of its results, the argument for an ID, the conversion of a value |
| `writer/container.hpp` | the content of a value, a tuple, and a list; `list_builder`; positions and separators |
| `writer/size_policy.hpp` | what each size policy puts around the content |
| `writer/output.hpp` | class `output`: the bytes, the first error, the open quotes, and escapes |

`size_policy.hpp` and `container.hpp` have the same names as in `parser/`, because both sides follow the schema there. The functions for elements and containers call each other, and the depth is that of the schema. The rest follows the work of the writer and has no counterpart. An earlier version mirrored the parser further: it passed split policies as arguments, although only the parser has overloads for them, and it had a `match.hpp` for the work of `frame_builder`.

`writer/output.hpp` uses `cursor::stands` from `parser/cursor.hpp` to compare sequences. The class knows only bytes, so it stays where it is. Which sequences need an escape, and in which order both sides look for them, is stated once, in `size::active_quote::escapable`. A shared function for the search was tried and rejected: it made the code of the writer 5 % larger at `-O2`, and 7 % at `-Os`.

## Risks / Trade-offs

- **A value with a separator gives a wrong frame without an error** → documented in `README.md`. Quotes with an escape are the way out for a `text`, if their closing marker has one byte. With a longer one, a text can end like the start of the marker. Of all 3280 texts of up to seven characters from `a`, `>`, and `%`, 820 were not read back from `<<`, `>>`, and `%%`, and 729 of them cannot be written with any placement of the escapes.
- **Quotes in quotes:** an escape protects a text only from the innermost quotes, so the closing marker of outer ones in it ends them too early → documented in `README.md`.
- **A calculated prefix or checksum can equal a terminator or a marker** → documented in `README.md`. The schema already allows this conflict, and a test would search the written bytes. With an 8-bit sum before `stop<3>`, 1970 of 100,000 random texts of seven letters were not read back. With a `length` over the text, all of them were.
- **A text codec that fills its field itself:** it gets the width of its field, except in quotes with an escape. There, the text is written without a width, because its escapes take a part of it, and the rest is filled with zeros.
- **The wrong builder in nested functions:** a function for an inner list can reach the builder of the outer one and append there. The compiler sees this only if the elements have different types → the examples use a different name for each level. The function can also call `fill` of the frame, which overwrites the outer frame. The spec forbids it → documented in `README.md`.
- **Quotes with `auto&`:** in a function that takes `auto& list`, C++ requires `list.template append<brackets>(value)` → the examples name the type, `list_builder<numbers>&`.
- **Error messages:** a wrong call is reported by a `static_assert` with a text that starts with `writer:`, but behind several levels of templates. The `compile_fail` tests find this text with GCC and MSVC.
- **Memory:** no heap. A `writer` holds only the callback.
- **Stack:** `output` takes 40 bytes on a 64-bit PC, and a `list_builder` 24. The largest stack frame of the example below is 320 bytes.
- **Code size and speed:** compared with a hand-written function for the same frame and the same tests of room and values. Measured with GCC 15.2 on a 64-bit PC. The frame has a `start`, a `length`, a terminated list of up to 32 decimals, a `;`-delimited tuple of a quotable text and an `enumeration`, a `checksum`, and a `stop`. The times are the best of 120 runs, for a frame of 50 bytes with two escapes:

  | | Hand-written | Writer |
  | :-- | :-- | :-- |
  | `-O2`: code | 2196 bytes | 4044 bytes |
  | `-O2`: time | 61 ns | 156 ns |
  | `-Os`: code | 1044 bytes | 3732 bytes |
  | `-Os`: time | 138 ns | 309 ns |

  The parser of this frame takes 10372 and 8660 bytes. Nothing was measured on a microcontroller.
- **Both directions disagree** → `tests/writer_round_trip.cpp` writes random frames that together cover every element, size policy, split policy, and framing field, and the parser must read the same values from all of them.
- **Concurrency:** `process` keeps its state on the stack. Calls of one writer may overlap only if its callback allows it, and each needs its own output.

## Found Along the Way

- `traits::is_covered` in `schema/traits/suffix_width.hpp` gives the MSVC warning C4189 (`length` is not referenced) in an application that compiles with `/W4`. The build of this project does not use `/W4`, so it stays clean.
