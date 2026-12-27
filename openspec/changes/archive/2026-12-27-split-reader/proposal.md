# Proposal

## Why

The knowledge of how a field is read is spread over the project. The class `reader` does three jobs in 367 lines: it moves through bytes, it understands quotes, and it knows what may end an element. What the bytes of a field mean is decided in eight overloads in `parser/`, far from the fields, and tied to the storage of the parser. A writer could not use them.

## What Changes

- `parser/` finds where a field starts and ends. Each field without members interprets its own bytes with a static `decode`, next to its declaration in `schema/fields/`. The parser stores the result.
- Each of these fields also gets a static `encode`, which writes the bytes of a value into the output of the caller and fills a fixed size with zeros. `size::dynamic` gets both functions for its prefix.
- `reader` is split by job: a cursor over bytes, the functions for quotes, and the reader that knows the endings.
- The search for two sequences in a row no longer calls itself.
- `parser/framing.hpp` and `parser/element.hpp` are removed.

Policies, accepted and rejected schemas, results, and errors of parsing stay the same.

**Out of scope:** the writer, which will add prefixes, terminators, enclosures, escapes, and separators; the codecs; the traversal of nested containers, which follows the schema; the order of the tests at a position; `make_reader` in `parser`; new policies or elements.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `value-codecs`: fields convert between their value and its bytes, in both directions.

## Impact

- `schema/fields/elements.hpp`, `schema/fields/framing.hpp`, and `schema/policy/size.hpp`.
- Everything in `parser/` except `match.hpp`, and the includes of `parser.hpp`.
- `frame_data.hpp` no longer needs `reader`.
- A new test file `tests/schema_conversion.cpp`. No existing test changes.
