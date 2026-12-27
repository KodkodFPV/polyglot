# Proposal

## Why

An empty case of an `enumeration` under `size::matched` occupies no bytes, so the next member starts in its place. The library still takes the `enumeration` for the start of the container and ignores the opening markers and cases of the next member. Valid frames lose elements without an error, and schemas that must be rejected compile.

A list separated by `,` holds pairs of such an `enumeration` and a text quoted with `"`. A two-byte field and `stop<'\n'>` follow the list:

| Input | Today | Expected |
| :-- | :-- | :-- |
| `"a\nb"XY\n` | no elements, 3 bytes consumed | one element with `a\nb`, 8 bytes consumed |

## What Changes

- The member behind an `enumeration` with an empty case under `size::matched` also counts as a start of the container.
- **BREAKING**: a schema is rejected if a separator or an end conflicts with an opening marker or a case of that member.

**Out of scope:** members behind an open-ended one, see `design.md`; an enclosure behind a nonempty case, where an end before reserved bytes is still found first; new policies or errors; simplifying the other size traits, which is the change `simplify-size-traits`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `enum-matching`: what starts in the place of an empty case.
- `enclosures`: the opening marker of a member behind an empty case.

## Impact

- `schema/traits/first_member.hpp`, which becomes `first_members.hpp`, `schema/traits/openings.hpp`, and `cases_start_with` in `schema/check/structure.hpp`.
- The parser code does not change. It uses the longer list of opening markers.
