# Design

## Context

See `proposal.md` for the motivation. What uses the two headers today:

| Trait | Parser | `check` |
| :-- | :-- | :-- |
| `field_boundary` | yes | yes |
| `reserved_width` | yes | yes |
| `independent_end`, `measure_element`, `measure_fields`, `content_size`, `size_limit`, `fits`, `content_width`, `member_width` | no | yes |

`wire_size::exact` is true only if every measured field is `size::fixed`. It is therefore a fact about policies and not about sizes.

## Goals / Non-Goals

**Goals:**

- The parser depends only on the facts that it uses.
- One calculation of the bytes behind an open-ended field, for frames, messages, and tuples.

**Non-Goals:**

- Fewer rules for possible sizes. Every schema that is rejected today stays rejected with the same first diagnostic.

## Decisions

### `fixed_width` replaces `exact`

```cpp
// The width of the fields in [begin, end), or nothing if one of them has no fixed size or there is no such range.
template<typename... Fields>
consteval std::optional<std::size_t> fixed_width(std::size_t begin, std::size_t end);
```

`wire_size` keeps only `minimum` and `maximum`.

### `suffix_width` replaces `boundary`, `reserved_width`, and `independent_end`

The suffix is what an open-ended field leaves to the fields behind it in its region. Only the end of that region differs:

| Field in | End of the region |
| :-- | :-- |
| a frame, covered by a `length` | behind the last field of the range |
| a frame, not covered | the marker: `stop`, or `delimiter` without a `stop` |
| a message or an implicit tuple | behind the last member |

`suffix_width<Index, Frame>` and `member_suffix_width<Split, Index, Fields...>()` return an `std::optional`:

- no value: the end cannot be found, and `check` rejects the schema;
- zero for every field that finds its own end, and for members with a slot of their own.

Today `find_boundary` tries the `length` first and then the marker. In a frame with a valid order and range, the second attempt never succeeds after the first one failed:

- If the range ends before the marker, the fields up to the marker include those up to the end of the range. If these are not all fixed, neither are those.
- If the range includes the marker, only fixed framing fields are added: the marker itself, and a `delimiter` behind a `stop`. Both attempts then succeed or fail together.

A covered field therefore needs only the `length`.

### The parser asks for the kind of end

```cpp
constexpr auto suffix = *traits::suffix_width<Index, Frame>;

const auto input = data.subspan(offsets[Index]);

if constexpr (traits::is_covered<Index, Frame>)
{
  // The size, the used bytes, and their check stay as they are.
  return detail::reader{input, size - used, err::id::field_invalid_length}.before(suffix);
}
else if constexpr (traits::is_open_ended<std::tuple_element_t<Index, fields_type>>)
{
  static constexpr detail::ending marker{std::tuple_element_t<traits::position_marker<Frame>, fields_type>::sequence};

  return detail::reader{input, detail::reader::unbounded, err::id::field_invalid_length}.until(marker).and_then([](const detail::reader& region) { return region.before(suffix); });
}
else
  return detail::reader{input};
```

`check` uses the same three traits to decide whether the marker is an ending of a root field.

Alternative that was rejected: finding the marker first and then going back by the suffix. The marker may stand inside an enclosure, so the content must be read in order anyway.

### Possible sizes move to `check`

`schema/check/wire_size.hpp` holds them in the namespace `polyglot::check`. `structure.hpp` is their only user, and the rule that structural checks live in `check` then holds for their calculations as well.

## Risks / Trade-offs

- **A changed decision that no test notices** → the change adds no test expectations. `compile_fail`, `schema_structure.cpp`, and the parser tests must pass without an edit.
- **More errors for a rejected schema:** the first diagnostic stays the same.
  - `check` also reports `to_region_end: requires an independent end…` for an open-ended field if the range of its `length` ends outside the frame, or if a field of unknown size follows a misplaced marker in the range. The marker was the second attempt there.
  - `parser` reads `suffix_width` without a check of its own. GCC then reports up to 11 errors instead of one or two. MSVC reported the same ones as before in the compared cases.
- **Runtime:** the same readers are built with the same constants. No effect on memory, speed, or concurrency is expected.
- **Sums beyond `std::size_t`:** `fixed_width` adds without saturation, unlike the old calculation. If fixed fields together exceed `std::size_t`, `process` can return `frame_not_ready` instead of `field_invalid_length`. No real frame reaches this size.
- **MSVC:** it rejects a lambda that returns the `std::optional` in the initializer of `suffix_width`, and the dereferenced result of `member_suffix_width` directly as an argument. The trait therefore uses a `consteval` function, and the parser binds the width to a constant first.
- **Checked beforehand:** GCC 15.2.
  - The old and the new choice of the end agree for all fields of about 11,000 generated frames. They differ only if a `length` range ends outside the frame, which `check` rejects anyway. These frames had no misplaced markers.
  - A prototype of the whole change passes the existing tests: 3827 assertions in 219 test cases, and all 150 `compile_fail` cases with their diagnostics. `schema_traits.cpp` was left out, because it names the replaced traits.
- **Compared in the review:** 2,000 random frames give the same messages of `check` with the old and the new headers. The 1,272 accepted ones also give the same results on 20,000 inputs each.
