# Proposal

## Why

The rules of `size` and `split` contradict each other. Quotes hide a terminator but not an outer closing marker, and before a checksum they protect a text only in some positions. Widths are written twice, while records of different lengths (TLV) cannot be described at all.

## What Changes

- **BREAKING** `split::fixed<N>` is removed. It repeats the size of its elements.
- **BREAKING** `size::to_region_end` becomes `size::implicit`: nothing on the wire states the size.
- A tuple ends behind its last member, and a list with a fixed count behind its last element.
- A closing marker is a sequence like a terminator, so `(2,"a)b")` and `[[1,2],[3]]` can be read.
- Without a `length`, the next field starts where the previous one ends. The marker is searched only for an unquoted text and for a list without separators.
- Two checks replace the calculation of exact widths.

```cpp
using option  = tuple<size::implicit, split::implicit, type, field<id::data, bytes<size::dynamic<1, u8>>>>;
using options = list<option, 0, 16, size::dynamic<1, u8>, split::implicit>;
```

**Out of scope:** counted lists, a mode for datagrams whose end is known, how the writer names quotes, and the set of quotes and escapes.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `field-boundaries`: open and closed elements, reserved fields, widths.
- `container-splitting`: ends of containers, no slots.
- `enclosures`: closing markers, declarations.
- `enum-matching`: fewer checks of cases.
- `frame-parsing`: enclosed containers are parsed as they arrive.
- `frame-writing`: escapes in nested quotes, widths.
- `schema-model`, `content-selection`, `value-codecs`: wording only.

## Impact

- Headers of the schema, the parser, and the writer; many tests; `README.md`.
- Starts after `add-writer` is archived, because it changes specs of that change.
