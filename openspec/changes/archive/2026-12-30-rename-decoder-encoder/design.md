# Design

## Context

See `proposal.md` for the motivation. The words `decode` and `encode` are already in use: a codec and a field convert one value with them. No type was named `decoder` or `encoder`.

## Goals / Non-Goals

**Goals:**

- One pair of names for the two directions, in code, tests, and documents.
- A diff that contains nothing but the replaced words.

**Non-Goals:**

- Better wording around the replaced names.

## Decisions

### `decoder` and `encoder`

A codec converts one value, and `decoder` and `encoder` convert a whole frame. The words mean the same on both levels.

| Alternative | Reason against it |
| :--- | :--- |
| `deserializer`, `serializer` | Long, and usually means storing objects. |
| `reader`, `writer` | Sounds even more like I/O, and `detail::reader` exists. |
| `unpacker`, `packer` | Suggests a dense binary format, but frames may be text. |

### The verbs stay

`parse_element()` finds the bytes of an element, and `decode()` converts them. Renaming the first one to `decode_element()` would hide this difference. For the same reason the capabilities keep the names `frame-parsing` and `frame-writing`.

### Texts that a delta cannot change

A delta changes requirements, but neither a `Purpose` nor the name of a scenario. Four purposes and three scenario names contain the old words. They are changed directly in `openspec/specs/` in the commit that archives this change.

## Risks / Trade-offs

- [A replacement changes more than the names] -> The reverse replacement must give the old files again.
- Memory, speed, and behavior do not change.
