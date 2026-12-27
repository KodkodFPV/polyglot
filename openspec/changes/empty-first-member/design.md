# Design

## Context

See `proposal.md` for the motivation. `first_member<T>` names one type: the first member of a tuple, the element of a list, or `void`. Two places descend through it:

- `openings<Element>` collects the markers that may open an enclosure where the element starts. The parser and `check` both use this list.
- `cases_start_with` in `check` looks for cases that look like an omitted position or an end.

Both stop at the first member, even if it is an `enumeration` that matched its empty case.

## Goals / Non-Goals

**Goals:**

- One answer to "which members can start here" for the parser and for `check`.

**Non-Goals:**

- A general rule for members that can be empty.

## Decisions

### `first_members` is a list of types

`first_members<T>` is a `std::tuple` of the elements that can start at the first byte of `T`. It is empty where `first_member` was `void`: for an element without members, and behind a prefix or a mandatory marker. In an implicit tuple, the list goes on behind an `enumeration` with an empty case:

```cpp
// An empty case occupies no bytes, so the next member starts in its place.
template<typename T>
inline constexpr bool has_empty_case = false;

template<typename T, typename... Cases>
inline constexpr bool has_empty_case<enumeration<T, size::matched, Cases...>> = (Cases::sequence.empty() || ...);

template<typename Split, typename First, typename... Rest>
consteval auto find_first_members()
{
  if constexpr (sizeof...(Rest) > 0 && is_split_policy_implicit<Split> && has_empty_case<First>)
    return std::tuple_cat(std::tuple<First>{}, find_first_members<Split, Rest...>());
  else
    return std::tuple<First>{};
}
```

Under `delimited`, a separator stands before the second member, and a slot of `fixed` is never empty, so these containers keep one first member.

`openings` joins the markers of all first members, and `cases_start_with` tests the cases of all of them. The parser code stays as it is.

### Only `matched` needs this

An element under `to_region_end` or `quotable` can also be empty, but only fields of fixed size may follow it. A `matched` field finds its own end, so any field may follow it, also a quoted one.

Alternatives that were rejected:

- A trait that tells for every kind of element whether it can be empty. It needs five cases for the schemas described under the known limit below.
- Only a stricter check, with the parser unchanged. The frame in `proposal.md` is a valid schema, so only the marker list of the parser can correct its result.

## Risks / Trade-offs

- **Known limit, open-ended members:** behind an open-ended member, a fixed tuple or list can still start with a quoted member, or an `enumeration` with a case that conflicts can follow, also as the first member of a fixed container. If the open-ended member is empty, the start of the element can be taken for a separator or an end, as today.
- **Known limit, nonempty cases:** behind a nonempty case, an end before reserved bytes is still found first, also inside the enclosure that follows. In the frame of `proposal.md`, `A"\nb"XY\n` still gives no elements. This is the rule "End behind reserved bytes" of `container-splitting`, and a `length` avoids the test.
- **Deliberately too strict:** the next member counts even if it can never stand in the place of the empty case, because a nonempty case is a prefix of its marker or case. An example is a list terminated by `AB`, of tuples with the cases `A` and empty and then the case `AB`: every element starts with `AAB`, but the schema is rejected. If such a marker only looks like the start of an element, parsing returns `field_invalid_quote` instead of ending the list. An exact rule would need a filter for markers and cases, which these rare schemas do not justify.
- **Other results for the same input:** the marker behind an empty case now wins over an end that is tested before reserved bytes. If the reserved field itself starts with that marker, the parser tries to open an enclosure. This is the existing rule for a first member, and a `length` avoids the test.
- **Speed and size:** the lists are computed at compile time. Only a schema with such an `enumeration` tests more markers at a position. No heap, no new state, and no effect on concurrency.
- **Checked beforehand:** a prototype of this design, compiled with GCC 15.2, rejects both conflicts of `specs/`, gives the expected results for both inputs, and accepts all schemas of `tests/schema_structure.cpp`.
