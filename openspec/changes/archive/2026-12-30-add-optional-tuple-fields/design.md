# Design

## Context

See `proposal.md` for the motivation and `specs/` for the behavior. Three facts shape the approach:

- `content` and `frame` accept only the type `field` itself, so they reject any other type without a new rule.
- The decoder clears every field of the frame before it parses it. A member that is not reached is therefore already empty.
- The encoder writes in one pass and learns only at run time whether a `std::optional` has a value.

## Goals / Non-Goals

**Goals:**

- The marker is known to `tuple` and to the code that counts positions. Everything that finds, decodes, or writes an element does not see it.
- The rules about its place stand in `check`.

**Non-Goals:**

- Telling an absent field from reserved bytes where the next field needs bytes. See the risks.

## Decisions

### The marker is a type around a field

```cpp
template<concepts::is_field Field>
struct optional : Field
{
  using field_type = Field;
};
```

It inherits the ID, the element, and the size policy. `concepts::is_optional` recognizes it in the way of `concepts::is_field`, and `tuple` takes both. `traits::required_count<Fields...>` is the number of fields without the marker.

Alternatives that were rejected:

- A minimum count as a parameter of `tuple`. It repeats what the list of fields shows, and has to change with it.
- A third parameter of `field`. Every specialization for `field<Id, Element>` would have to name it, and a `frame` could then hold an optional field unless a new rule rejects it.
- The names `optional_field` and `trailing`. The first looks like a `field` with its own ID and element, and the second does not say that the field may be missing.

The encoder has an internal `detail::is_optional` for `std::optional`. It becomes `is_omittable`, so that one name has one meaning.

### Only four places look through the marker

| Place | Change |
| :-- | :-- |
| `storage` of a tuple | Holds `storage<typename Fields::element_type>`, so the decoder and `frame_data` work with the plain element |
| `content_size` of a tuple | Measures `Fields::element_type` |
| `position_id` of a tuple | Compares the ID of every member, as for a `content` |
| `has_unique_ids` | Also compares the IDs of optional fields |

The alternative, a specialization for `optional` beside each one for `field`, needs more code. A forgotten one would compile and give a wrong answer, for example in `is_open`.

### `check` validates the place

`check_children` for a tuple gets two assertions. It runs for tuples at every depth, also in lists and messages:

```cpp
static_assert(traits::is_split_policy_delimited<Split> || traits::required_count<Fields...> == sizeof...(Fields), "optional: only a tuple with split::delimited may have optional fields");
static_assert(std::ranges::is_sorted(std::array{concepts::is_optional<Fields>...}), "optional: a required field must not follow an optional one");
```

The declaration of `tuple` gets no such rule, so an invalid tuple fails when a decoder or an encoder uses it. The unique IDs stay where they are checked today.

### The smallest content

| Fields without the marker | Smallest content with separators |
| :-- | :-- |
| none | empty |
| one, and no optional field | the field, at least one byte, as today |
| one, and optional fields | the smaller one of that and a separator |
| more | the separators between them |

The largest content does not change.

### The decoder asks the same question again

`parse_members` gets the required count as a template parameter. If no position follows, a member before that count is an error, and one behind it returns without a change:

```cpp
const auto more = Index == 0 ? follows(content, split::implicit{}) : follows(content, split_policy);
if (!more)
  return more.error();
if (!*more)
  return Index < RequiredCount ? std::optional{err::id::container_invalid_count} : std::nullopt;
```

A negative answer of `follows` does not move the content, so the members behind an absent one get the same answer. No flag has to end the loop. A message has no separators and never asks.

Behind the members, empty content stays an error only if the required count is not zero. If it is zero and the content has no bytes, the tuple is cleared, as a list is today: reserved bytes hide the end from the first element, which may have accepted no bytes, for example with the empty case of an `enumeration`. The test for further positions does not change. No new wait arises, because `follows` already runs behind every member today.

### The encoder counts the separators that it owes

Before each member except the first, a counter grows. An omitted optional field leaves it as it is. Every other member first writes the separators that are owed:

```text
given      5   nullopt   nullopt   7
owed       0   1         2         3 -> 0
written    5                       ,,,7
```

The counter is all that is kept, and the values are still written directly. Separators that are owed at the end are never written.

If one field has no marker, others have it, and the position of the output has not moved, one separator is written. This looks at the bytes and not at `std::nullopt`, because an empty text in the first field also leaves no bytes.

Whether a value is omitted is asked by its own function, which only reads it. The lookup of the argument, with its two assertions, moves into one function that both this question and `write_field` use, so a missing `set` gives the same diagnostic as today.

## Risks / Trade-offs

- **Reserved bytes behind the tuple can look like its next field.** If a tuple with only optional fields is empty, or if it holds the single separator, a next field with quotes or a fixed size is parsed from the reserved bytes and fails. → Same limit as for lists. The README already recommends a `length` or a terminator there, and will name this case as well.
- **The encoder cannot fill a `fixed` tuple with separators at its end.** With `size::fixed<3>`, `5,,` is received, but writing gives `5` and `field_invalid_size`. → Without the marker, the separators are written as today.
- **A container needs a position for a tuple without positions.** If a list with `MinNum` 1, or a tuple with one field and without the marker, holds only a tuple whose fields are all omitted, its content is empty, and the decoder returns `container_invalid_count`. The encoder writes it without an error, as it does today for a single empty text. → Mark the field around the inner tuple as optional too, or use `MinNum` 0.
- **`polyglot::optional` and `std::optional` stand close together in an application.** → The documentation says that the marker is about the position, and that any field between separators can be omitted.
- **Resources:** the size of the storage does not change, and nothing is allocated. The encoder keeps one counter on the stack for each open tuple. The decoder tests for an end or a separator once for each absent field. Without the marker, the decoder makes the same tests as today.

## Found Along the Way

- "Fields before a marker" in `README.md` does not name a tuple without optional fields that ends with an omitted field in quotes. For two quoted fields, a two-byte field, and `stop<';'>`, the decoder returns `field_invalid_quote` for `"1",XY;`. The specs state this behavior, only the README is incomplete.
