# Design

## Context

See `proposal.md` for the motivation and `specs/` for the rules. Today `parser` holds one `frame` that is both the description and the result:

- `bytes`, `value`, `enumeration`, `length`, and `checksum` have a `value`, a text also has a `quote`, and a `list` has a `count` and `MaxNum` whole elements with their codecs.
- `contents` holds a variant of messages, and `select()` creates the selected one anew.
- `frame_data` refers to the elements themselves.

Without the results, the only data left in a schema would be codec objects. All library codecs are empty, and no test sets anything in one. The change `add-frame-content` already decided that a codec takes its settings as template parameters, but nothing enforces it: with an offset of 10 set in both codec objects, the input `01 01` gives 11 in the header and 1 in the message.

## Goals / Non-Goals

**Goals:**

- A schema that is only a type, so that a writer can use the same one later.
- One place that says what the parser stores for each kind of field.
- The same results, errors, and callback interface as before.

**Non-Goals:**

- A place for the values of a writer. It may need another shape, for example values that the application already holds.
- A public type for the storage. The application sees it only through `frame_data`.
- Settings that are known only at runtime, such as a calibration factor. The application applies them to the decoded value.

## Decisions

### A codec has no state

The concept `codec_value` in `schema/concepts.hpp` also requires `std::is_empty_v<Codec>` and `std::default_initializable<Codec>`. `value`, `checksum`, `length`, and `size::dynamic` all use it, directly or through `codec_length`, so no other check is needed. The parser decodes with `Codec{}`.

### The schema has no members

```cpp
template<concepts::size_policy SizePolicy, concepts::split_policy SplitPolicy, concepts::is_field... Fields>
struct tuple : size_policy<SizePolicy>
{
  using split_policy_type = SplitPolicy;

  static_assert(...);
};
```

- `frame` has no constructor and names its fields as `fields_type`, which `parser` reads today from the member `fields`.
- `value`, `length`, `checksum`, and `size::dynamic` name their codec as `codec_type`. The checks that use `decltype(...::codec)` use this name.
- `policy_size` and `split_policy` are no longer objects. Policies select an overload as before, created where they are needed: `typename Element::size_policy_type{}`.
- `parser` keeps the argument for the frame, because it lets the compiler deduce the type of the callback. It does not store the frame.

Alternative that was rejected: a schema object that keeps codecs with settings beside the storage. Every parser function would need both the element and its result, although `bytes` and `enumeration` need nothing from the element, and `start`, `stop`, and `delimiter` have no result. It would serve only settings that are known at runtime, which codecs do not have.

### `storage` names the element

`parser/storage.hpp` declares one template in `polyglot::detail`, with one specialization for each kind of field:

| Schema type | Storage |
| :-- | :-- |
| `bytes` | `value`: `optional` of a byte span |
| `value<T>`, `checksum<T>` | `value`: `optional<T>`; a text also has its `quote` |
| `enumeration<T>` | `value`: `optional<T>` |
| `length` | `value`: `optional<std::size_t>` |
| `start`, `stop`, `delimiter` | empty |
| `field<Id, Element>` | derived from the storage of `Element` |
| `tuple`, `content`, `frame` | `members`: `std::tuple` with the storage of each member |
| `list` | `elements`: `std::array` with the storage of `MaxNum` elements, and `count` |
| `contents` | `active`: `std::variant` with the storage of each message |

```cpp
template<typename T>
struct storage;

template<typename T, typename Policy, typename Codec>
struct storage<value<T, Policy, Codec>>
{
  std::optional<T> value;
};

template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
struct storage<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>
{
  std::array<storage<Element>, MaxNum> elements{};
  std::size_t                          count = 0;
};
```

The type of a storage names its element, so `storage<Element>&` replaces `Element&` in the parser functions, and no function gets another parameter:

```cpp
template<typename Element>
std::optional<err::id> parse_position(reader& content, const split::implicit&, storage<Element>& result)
{
  return parse_element(content, typename Element::size_policy_type{}, result);
}

template<typename T, typename Policy, typename Codec>
std::optional<err::id> decode(std::span<const std::uint8_t> bytes, storage<value<T, Policy, Codec>>& result);
```

Because the storage of a `field` derives from that of its element, an overload for an element also accepts a field with one, as today. A small model of these overloads selects the same ones with GCC and MSVC.

Alternatives that were rejected:

- A nested `storage_type` in each element keeps both parts close, but then the schema again knows what a parser stores.
- Values that only refer to the input and are decoded by `get`. An invalid value must be reported before the callback, so every value would be decoded at least twice, and a span takes more memory than a small number.
- `bytes` and texts that own their data. They would need a maximum size in every schema, and lists would reserve it `MaxNum` times. A short value of fixed size can already own its bytes: `value<std::array<std::uint8_t, 6>, size::fixed<6>, Codec>`.

### `frame_data` refers to the storage

`frame_data<Container>` keeps its template parameters, so callbacks do not change. It holds a `const detail::storage<Container>&`, and its constructor takes that instead of the container.

`traits/field.hpp` only reaches into schema objects, so it is removed. One function in `parser/storage.hpp` finds a field by its ID for frames, tuples, and messages, because their storage has the same member `members`. The parser reads the length and the checksum by their position.

### The parser holds only the storage

```cpp
detail::storage<Frame> m_storage;
frame_data<Frame>      m_data;
Callback               m_callback;
```

## Risks / Trade-offs

- **Memory:** a codec takes one byte in every element today, and with padding up to the alignment of its value. The storage of an element holds only a part of its members, so none becomes larger. Sizes with GCC on a 64-bit target:

  | | Element today | Storage |
  | :-- | :-- | :-- |
  | `value<std::uint8_t>` | 3 | 2 |
  | `value<std::uint32_t>` | 12 | 8 |
  | `value<std::string_view>` | 40 | 32 |
  | list of 100 `std::uint8_t` | 312 | 208 |
  | list of 8 records with `std::uint8_t` and `std::int16_t` | 96 | 56 |

- **Code size and speed:** the same number of arguments as before, so neither should grow. The measured frame has a length, a list of up to 32 decimals, and a tuple with a quotable text. GCC 15.2 on a 64-bit PC, for calls with 61 bytes, three alternating runs of each program:

  | | Before | After |
  | :-- | :-- | :-- |
  | Parser object and callback | 352 bytes | 256 bytes |
  | `-O2`: code | 9740 bytes | 9340 bytes |
  | `-O2`: best time, median time | 1116 ns, 1255 ns | 1067 ns, 1308 ns |
  | `-Os`: code | 7888 bytes | 7808 bytes |
  | `-Os`: best time, median time | 4357 ns, 4724 ns | 4328 ns, 4838 ns |

  The times differ by less than they do between two runs of the same program.
- **Stack:** `clear()` resets the storage in place. Assigning an empty one could put a whole list on the stack.
- **Concurrency:** unchanged. A parser serves one caller at a time.
- **Many edited tests:** `frame{{}, {}}` becomes `frame{}` in most test files, which could hide a changed expectation → the storage comes first, while parser tests stay untouched, and the construction changes in a step of its own.
