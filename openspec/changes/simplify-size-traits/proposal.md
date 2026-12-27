# Proposal

## Why

The traits for sizes and boundaries are harder to read than the facts they state. `wire_size.hpp` answers two questions at once: how many bytes the fixed fields behind a field occupy, which the parser needs, and which sizes an element can have at all, which only `check` needs. `boundary` encodes the end of a field as a field number that the parser must decode again.

## What Changes

- A small trait states the fixed width behind a field. The root of a frame and the members of a container use the same calculation.
- `make_reader` in `parser` asks directly whether a `length` covers the field or whether the field is open-ended. `boundary` and `field_boundary` are removed.
- The calculation of possible sizes moves from `schema/traits/` to `schema/check/`, without its flag `exact`.

No requirement changes, so the change sets `skip_specs: true`. Accepted and rejected schemas, the first diagnostic of a rejected one, results, and errors stay the same. There are two exceptions, which `design.md` describes: a rejected schema can get more errors behind the first one, and fixed fields that together exceed `std::size_t` can give another error.

**Out of scope:** `openings` and `first_members`; simplifying the rules for possible sizes themselves; the class `reader`; new policies.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

None.

## Impact

- `schema/traits/boundary.hpp` and `schema/traits/wire_size.hpp` are replaced by `schema/traits/suffix_width.hpp` and `schema/check/wire_size.hpp`.
- `parser.hpp`, `parser/container.hpp`, and `schema/check/structure.hpp`.
- The assertions of `tests/schema_traits.cpp` on the replaced traits. No other test changes.
- The change `empty-first-member` comes first, because both edit `schema/check/structure.hpp`.
