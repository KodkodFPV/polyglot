# Proposal

## Why

Up to three layers decide where an element ends, quotes work only in a `tuple` or `list`, and an outer container cuts its content before it knows about quotes further in. A writer also needs codecs that report what they wrote, and text without escapes.

## What Changes

Model:

- **BREAKING**: every element, also a container, finds its own end. Its container only says which sequences may end it. A separator or terminator inside an element that ends by another rule is content.
- **BREAKING**: two size policies for any element replace `split::quoted`: `size::quoted<Quotes...>` requires an enclosure, and `size::quotable<Quotes...>` also accepts an element without one.
- **BREAKING**: `size::quote<Open, Close, Escape>` has two markers, and a doubled escape is one escape.

Text and codecs, already implemented:

- **BREAKING**: `text` is read with `get<Id>(buffer)`, which removes its escapes.
- **BREAKING**: `encode` returns the written size and writes only the value.
- **BREAKING**: `Width` replaces `ZeroPadding` in the ASCII number codecs.
- The unused `elib` dependency is removed.

```cpp
using name = field<id::name, value<std::string_view, size::quoted<double_quote>, text>>;
using row = tuple<size::terminated<'\n'>, split::delimited<','>, name, code>;   // "my home",42
```

**Out of scope:** the writer; message IDs; escapes outside enclosures.

## Capabilities

### New Capabilities

- `enclosures`: quoted elements, their markers and escapes.

### Modified Capabilities

- `container-splitting`: ends of elements and containers.
- `field-boundaries`: terminators, markers, conflicts, and widths.
- `enum-matching`: cases that contain a separator.
- `frame-parsing`: when a container waits for input.
- `frame-data-access`: text without escapes.
- `value-codecs`: `encode`, widths, and empty text.

## Impact

- Codecs, policies, schema checks, `frame_data`, and the parser.
- Custom codecs, and every schema with quotes or `text`.
