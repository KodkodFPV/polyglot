# Proposal

## Why

Many text formats let a sender leave out the last fields of a row, together with their separators: `5,abc,7`, `5,abc`, and `5`. A `tuple` needs every declared position and rejects the last two, and a `list` cannot hold fields of different types.

## What Changes

- `polyglot::optional<Field>` marks a field whose position may be missing at the end of a `split::delimited` tuple. Anywhere else, it does not compile.
- An absent field reads like an omitted position.
- A tuple with only optional fields may be empty.
- `fill` still needs every field. The encoder writes no separators for omitted optional fields at the end: `5`, not `5,,`.
- If a tuple with a required field would get no bytes that way, the encoder writes one separator, because empty content has no positions.

```cpp
using row = tuple<size::implicit, split::delimited<','>, channel, optional<name>, optional<width>>;
```

The name follows `polyglot::tuple` and `polyglot::list`, which also share theirs with the standard library.

Schemas without the marker keep their results and bytes.

**Out of scope:** `list`, the split and size policies, and the error codes; rejecting an omitted required position, such as `5,,7`; a tuple without bytes, or with a single separator, before reserved fields if its next field needs bytes, as in lists; other repositories.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `schema-model`: the marker, where it may stand, and its ID.
- `container-splitting`: the number of positions, empty content, and absent fields.
- `field-boundaries`: the smallest content of a tuple.
- `frame-filling`: omitted optional fields.

## Impact

- `check::validate_structure`, which rejects a misplaced marker, and the size checks.
- The containers and traits in `schema/`, the storage, and both `container.hpp` files.
- Tests, `compile_fail` cases, and `README.md`.
