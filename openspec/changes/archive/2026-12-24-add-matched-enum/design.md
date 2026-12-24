# Design

## Context

See `proposal.md` for the motivation and `specs/` for the rules. Three facts about the current code shape the approach:

- `detail::process()` takes two steps for every element: `content()` finds the bytes from the size policy alone, then `parse_content()` interprets them. An `Enum` compares complete value bytes with its cases in the second step.
- Every element derives from `Size<Policy>`, and a `Field` derives from its element.
- `check_element()` already carries the sequences that are searched for around an element (`Scans`), but compares only terminators and separators with them.

## Goals / Non-Goals

**Goals:**

- One `process()` for all elements, without a branch for `Matched`.
- No state between calls and nothing stored in the policy.

**Non-Goals:**

- Faster matching, such as sorted cases or a search tree. The number of cases is small.

## Example

```cpp
enum class Reply { Unknown, Ok, Signal };
enum class ID { Reply, Text };

using Key = Field<ID::Reply, Enum<Reply, size::Matched, CaseStr<Reply::Ok, "OK">, CaseStr<Reply::Signal, "+CSQ: ">, CaseStr<Reply::Unknown, "">>>;
using Text = Field<ID::Text, Bytes<size::ToRegionEnd>>;

using Ok = Content<match::Equals<ID::Reply, Reply::Ok>>;
using Signal = Content<match::Equals<ID::Reply, Reply::Signal>, Text>;
using Unknown = Content<match::Equals<ID::Reply, Reply::Unknown>, Text>;

using Response = Frame<Key, Contents<Ok, Signal, Unknown>, Stop<'\r', '\n'>>;
```

| Input | Key | Text |
| :--- | :--- | :--- |
| `OK\r\n` | `Ok` | none |
| `+CSQ: 21,0\r\n` | `Signal` | `21,0` |
| `RING\r\n` | `Unknown` | `RING` |

The line end stays in one place, the `Stop`, instead of in every case.

## Decisions

### `content()` takes the element instead of its policy

`Matched` is the only policy that needs more than itself: the cases. If `content()` receives the element, the present overloads bind to its `Size<Policy>` base and the new one to the `Enum`:

```cpp
template<std::size_t N>
ExtentResult content(Region region, const Size<size::Fixed<N>>&);

template<typename T, typename... Cases>
ExtentResult content(Region region, const Enum<T, size::Matched, Cases...>& element)
{
  std::optional<std::size_t> longest;

  for (const auto& entry : element.entries)
  {
    const auto size = entry.sequence.size();
    const auto arrived = std::min(size, region.available.size());

    if (size > region.end || !std::ranges::equal(region.available.first(arrived), entry.sequence.first(arrived)))
      continue;

    // The case agrees with every received byte and needs more of them, so it is longer than any complete one.
    if (arrived < size)
      return std::unexpected(err::ID::FrameNotReady);

    longest = std::max(longest.value_or(0), size);
  }

  if (!longest)
    return std::unexpected(err::ID::FieldInvalidEnum);

  return Extent{region.available.first(*longest), *longest};
}
```

The empty case needs no special treatment: it always agrees, and every other complete case is longer.

`parse_content()` does not change. It receives exactly the bytes of one case and finds its value as under any other policy. The cases are compared twice, which is cheaper than a second way to store a value.

Alternatives: a branch on the policy inside `process()` mixes one policy into code that all elements share. An overload of `process()` for `Enum` is never chosen for a `Field`, because the general template matches the derived type better.

### Only `Enum` accepts the policy

`traits::is_size_policy` keeps its four policies, so `Bytes`, `Value`, `Tuple`, and `List` reject `Matched` without a change. A new trait `is_size_policy_matched` extends only the constraint of `Enum`.

### The width stays unknown

`traits::wire_size()` and `traits::fits()` already treat every policy they do not name as content between the shortest and the longest case, without an exact width. `Matched` therefore needs no change there. If all cases have one length, `size::Fixed<N>` states it.

### Cases are compared with the surrounding scans

`check_element()` compares each case with the `Scans` it already receives. They hold exactly the sequences of the rule: terminators and separators of enclosing containers and a scanned marker, without a separator behind an enclosure of its own container. The check does not depend on the size policy, because all of them stop at the end of the region.

The terminator of the `Enum` itself remains a check of its declaration, which also covers a match across the join.

### A frame must occupy at least one byte

So far every field except one in an empty message needed a byte for itself or for the marker that ends it. An empty case breaks that. The check of the member count in `check_message()` becomes a check of the smallest wire size of the frame together with the message. The same check applies to a frame without `Contents`.

### Where each check lives

| Check | Place |
| :--- | :--- |
| `Matched` on another element | constraint of that element |
| Case that contains a surrounding sequence | `check::validate_structure` |
| Frame that could be empty | `check::validate_structure` |

## Risks / Trade-offs

- **A case that starts another one waits.** With `+CREG` and `+CREGX`, the input `+CREG` is not complete until one more byte arrives → end the cases with the byte that follows them, as in `+CREG: `.
- **An empty case hides invalid input.** Every unlisted key is accepted → it is opt-in, and a later field or the `Stop` still has to match.
- **An empty case in an implicit list makes no progress.** The repetitions are limited by `MaxNum`, and the remaining bytes are then reported as an error.
- **The check for an empty frame is conservative.** It ignores the match policy, so it also rejects a message without fields that only the case `OK\r\n` selects, if the key has an empty case as well → put the line end into a `Stop`. An exact check would have to follow the match policies of all earlier messages.
- **A surrounding sequence can start inside a case.** With `Stop<'\r', '\r'>`, the case `OK\r` under `size::ToRegionEnd` compiles but never matches, because the stop is found one byte early → parsing reports an error, never a wrong value.
- **Schemas that compiled may be rejected.** Only cases that could never match are affected.
- **Cost:** no additional storage, and time proportional to the total length of the cases. Each call on partial input compares them again, like all reparsing.
- **Concurrency:** unchanged. A parser serves one caller at a time.
