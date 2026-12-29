# Design

## Context

See `proposal.md` for the motivation and `specs/` for the behavior. Three mechanisms cause most of the complexity today:

| Mechanism | Where it lives |
| :-- | :-- |
| A look ahead over reserved bytes, and the precedence of opening markers that it needs | `reader::find_place`, `behind`, `traits/openings.hpp`, `traits/first_members.hpp`, `starts` and `follows`, a large part of `check/structure.hpp` |
| Exact widths of nested elements | `accepts`, `fits`, `member_width`, and `content_width` in `check/wire_size.hpp`; 30 of the 70 recursive `compile_fail` cases |
| A separate search for a closing marker, before the content is parsed | `take_enclosure`, `set_quote` |

Reserved bytes are fields of a known width between an open element and the sequence that ends its region, such as a checksum before `stop`.

## Goals / Non-Goals

**Goals:**

- One way to find an end: an element ends itself, or the nearest sequence around it ends it.
- Every schema states a width once.
- The parser and the writer keep one schema, and the round trip holds.

**Non-Goals:**

- Detecting at compile time that a marker can occur in the data or in a reserved field.
- Fewer quotes or escapes. Several quotes, markers of several bytes, escapes, and `quotable` containers stay.
- Counted lists, and frames whose end the application knows, such as datagrams. Both fit into the model and can follow.

## Decisions

### Open or closed is a trait of the element

```cpp
// Does something around the element have to end it?
template<typename Element>
inline constexpr bool is_open = is_size_policy_implicit<typename Element::size_policy_type> || is_size_policy_quotable<typename Element::size_policy_type>;

template<typename... Fields>
inline constexpr bool is_open<tuple<size::implicit, split::implicit, Fields...>> = (is_open<Fields> || ...);

template<typename Element, std::size_t N>
inline constexpr bool is_open<list<Element, N, N, size::implicit, split::implicit>> = is_open<Element>;
```

`check`, the parser, and the known width of a field use this one trait. A `delimited` container is always open, because only what stands behind it tells whether its last position is omitted.

A count therefore ends a list if it is fixed. The old rule, that a count never does, made the author calculate the bytes of an array, although a list of exactly eight elements is the same as a tuple of eight equal members.

Alternative that was rejected: a separate policy for containers beside `to_region_end`. It needs rules about which policy may stand where.

### The next field starts where the previous one ends

The reader keeps a list of sequences, as today, each with the number of bytes reserved before it. Only two kinds of content are searched, up to the nearest sequence, and leave these bytes:

- an unquoted `bytes`, `value`, or `enumeration`
- a list without separators and with a variable count, which is cut out and then parsed like known content

Everything else ends itself. A `delimited` container ends where no separator follows, and the reserved fields start there.

A separate model of this rule, not the library, was compared with the present parser on 100,000 valid frames of each kind. They had four reserved bytes and `stop<';'>`:

| Frame | Parser | Correct | Wrong without an error | Error or waiting |
| :-- | :-- | --: | --: | --: |
| Comma row, `;` inside quotes, checksum as text | now | 90,640 | 8,735 | 625 |
| | new | 100,000 | 0 | 0 |
| The same row, random binary checksum | now | 89,938 | 9,154 | 908 |
| | new | 97,912 | 307 | 1,781 |
| Three-byte records with `;` inside, checksum as text | now | 92,629 | 7,371 | 0 |
| | new | 70,405 | 5,270 | 24,325 |

The shares depend on how often the generator put `;` into the data. Without `;` in records and checksum, both parsers read the last kind correctly.

Alternatives that were rejected:

- The first marker always ends the region. It would break rows such as `"a;b",c;` and records with a marker byte.
- Codecs state which bytes they accept, and `check` rejects reserved fields that may hold the marker. It rejects raw `bytes` before a marker, even if the author knows their values. The present rule stays: an open field needs a `length`, a `stop`, or a `delimiter`.
- Known-width fields behind an open one require a `length`. A text with a hexadecimal checksum before `\r\n` is a common format.

### A closing marker is a sequence with an escape

`quoted` parses like `terminated` with an opening marker before it. The closing marker is the only sequence that the content sees, and the reader holds the escape of the innermost quotes:

- A search skips a complete `Escape + Escape` and `Escape + Close`.
- A closing marker that starts such a pair ends nothing, and quotes with `Escape == Close` wait for the byte behind it. Only behind the last member of an implicit tuple does it always close, because nothing else can stand there. Two neighboring fields in such quotes can then be read.
- A text takes the quotes from its reader, so `set_quote` no longer walks through finished results.

An enclosed container has no known end any more. Its elements are parsed as they arrive.

Alternative that was rejected: quotes with escapes for values, and brackets without escapes for containers. Texts in an enclosed list need escapes: `"a\"b,c"`.

### Two checks instead of exact widths

A container with `size::fixed<N>` compares `N` with its smallest and largest content, and under `split::implicit` all its elements must be closed. Applied to the 30 schemas that `compile_fail` rejects because of widths, with each slot written as a tuple of a fixed size, the two checks reject 28. The other two are lists of two-byte elements in an odd number of bytes. They compile, and every frame fails.

`minimum` and `maximum` stay, because a frame must occupy a byte, and a prefix must be able to state the smallest content.

### Sequences are compared only with the element at the position

Without the look ahead, a separator or an end is tested first, and an opening marker needs no precedence. `check` then compares these sequences with the opening markers and cases of the element that starts there. It no longer follows first members or empty cases further in.

## Changed results

Existing tests may change only where the delta specs or this table say so. Every other expectation stays.

| Input | Now | New |
| :-- | :-- | :-- |
| Bytes behind the last member of a `terminated` implicit tuple | `field_invalid_size` | `field_invalid_terminator` |
| The same for a root tuple with `size::implicit` before a `stop` | `field_invalid_size` | `field_invalid_stop` |
| The same in an enclosed implicit tuple | `field_invalid_size` | `field_invalid_quote` |
| Too few bytes in a known region for an implicit list of a fixed count with `size::implicit` | `container_invalid_count` | the error of an element that does not fit |
| Invalid element of an enclosed container that is not complete | `frame_not_ready` | the error of the element |
| Invalid element of a closed container behind a `length`, before the container is complete | `frame_not_ready` | the error of the element |
| Closed container that is shorter than its `length` states | `field_invalid_size` | `field_invalid_length` |
| Reserved bytes that start with the separator, such as `a,b,\n` with one of them | read | an error |
| Empty list, or last position omitted, before reserved fields, if the element requires quotes or is a container that needs bytes | read | an error, such as `field_invalid_quote` or `container_invalid_count` |
| Last position without bytes before reserved fields, if the element is closed or a container and needs none, such as an `enumeration` with an empty case | omitted | present, with the value of that case |
| Implicit list with a variable count before reserved fields, with the marker inside an element | read, unless a marker stood where the look ahead found it | cut at the marker |
| Other bytes than a separator behind a closed element before reserved fields | `field_invalid_separator` | the error of what follows, such as `field_invalid_stop` |
| Marker of an enclosed container inside an element that ends itself | `field_invalid_quote`, or another error | read, or `frame_not_ready` until the closing marker arrives |
| Opening marker that starts with a separator or an end around it | valid | rejected |

## Results

The old and the new parser read the same 342,000 inputs of 57 schemas, which together use every element, size policy, split policy, and several quotes: valid frames, changed ones, and random bytes. In 32 schemas, every result is equal, or only the code of an error differs. All other differences belong to "Changed results". Each valid frame that only the old parser read has a marker or separator in a reserved field, a marker in a list without separators, or an empty last position or list of the kind in the table. Such frames were frequent, because the generator filled the reserved fields with random bytes, among them many separators and markers.

Measured with GCC 15.2 for a program with three parsers and one writer, before and after:

| | Before | After |
| :-- | --: | --: |
| Lines of the schema, parser, and writer, without empty ones | 3534 | 3326 |
| Code size with `-O2` / `-Os`, bytes | 19,744 / 16,928 | 19,500 / 17,536 |
| Length, records, checksum, `-O2` / `-Os`, ns | 186 / 551 | 160 / 328 |
| Row with quotes, `-O2` / `-Os`, ns | 476 / 1261 | 394 / 1060 |
| Row before a field and a marker, `-O2` / `-Os`, ns | 211 / 760 | 196 / 445 |
| Writer, `-O2` / `-Os`, ns | 76 / 302 | 74 / 304 |

The code shrank by 6 %, mostly in the schema. The parser kept its size, because its reader now also searches for closing markers. With `-Os`, the program grew by 3.6 %.

## Risks / Trade-offs

- **A marker in an implicit list before reserved fields can give a wrong frame without an error** → `README.md` says that binary data and binary checksums before a marker need a `length`. A `checksum` field finds almost all of these frames.
- **Fewer dead schemas are rejected**, such as a list terminated by `"` of tuples whose first member is quoted with `"` → the first test of such a schema fails.
- **A list that is cut out is read twice**, once for the sequence and once for the elements → only this kind of list, and both passes are linear.
- **Before a marker without a `length`, a list of quoted elements, or of containers that need bytes, cannot be empty** → an error reports it, and `README.md` names it. The old look ahead read such frames.
