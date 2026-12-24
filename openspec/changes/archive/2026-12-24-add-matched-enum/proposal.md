# Proposal

## Why

A header key selects the message in `Contents`, but every size policy finds the end of the key before comparing it with the enum cases. Keys without a common width or terminator, such as `OK\r\n` beside `+CREG: `, therefore cannot be cases of one `Enum`, although the cases themselves say where each key ends.

## What Changes

- A new size policy `size::Matched` ends an `Enum` field after the case that matches. Only `Enum` accepts it.
- The longest matching case wins, whatever the order of the declarations.
- The parser returns `FrameNotReady` only while a longer case is still possible, so `OK\r\n` is complete at once.
- When no case is possible any more, parsing returns `FieldInvalidEnum` without waiting for more input.
- An empty case means "none of the others", so a frame with an unlisted key can still be delivered.
- **BREAKING**: under every size policy, an `Enum` case that contains a sequence searched for around it no longer compiles. Such a case could never match.

```cpp
using Key = Field<ID::Reply, Enum<Reply, size::Matched, CaseStr<Reply::Ok, "OK\r\n">, CaseStr<Reply::Network, "+CREG: ">>>;
```

Match policies and `Contents` do not change.

**Out of scope:** a policy that prefers the shortest case, because longer cases that start with it could never match; wildcards; case-insensitive matching; cases for `Bytes` and `Value`; the writer.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `enum-matching`: matching that ends the field, and cases that can never match.
- `field-boundaries`: the new size policy and its place among the others.

## Impact

- `schema/policy/size.hpp`, the size policy traits, the elements, and `parser/element.hpp`.
- `check::validate_structure`: cases, and frames that could be empty.
- `README.md`: the size policy table and the text about keys of text protocols.
