# Design

## Context

See `proposal.md` for the motivation. `docs/schema.md` mixes rules, examples, rationale, and plans in one document of 423 lines. OpenSpec needs requirements of at most 500 characters, each with scenarios.

## Goals / Non-Goals

**Goals:** every rule of `docs/schema.md` has exactly one place in the specs, and every scenario describes behavior confirmed in the code.

**Non-Goals:** changing behavior, adding tests, or designing the writer.

## Decisions

- **One change instead of a gradual import.** The document is small enough to move at once, and two sources of truth would drift. The alternative, moving a section whenever its code changes, would keep both for months.
- **Eight capabilities along behavioral boundaries,** not source folders. A rule that touches two areas lives where its error or rejection is decided.
- **The writer stays in `docs/writer.md`.** Specs describe existing behavior only.
- **Compile-time rejections are contract.** The `compile_fail` tests run in CTest, so their scenarios carry no tag. Scenarios proved by a static assertion are tagged `[compile-check]`.

## Coverage of docs/schema.md

| Section | Destination |
| :--- | :--- |
| Schema model | `schema-model`, `frame-data-access` |
| Regions and slots | `field-boundaries`, `container-splitting` |
| Size policies, terminator conflicts | `field-boundaries` |
| Container size and element count | `container-splitting`, `schema-model` |
| Split policies, enclosure, positions | `container-splitting` |
| Resolving ToRegionEnd | `field-boundaries` |
| Framing fields and ranges | `framing-fields` |
| Enum parsing | `enum-matching` |
| Codecs | `value-codecs` |
| Structural rules | the capability that owns each rule |
| Parsing | `frame-parsing` |
| Frame data access | `frame-data-access` |
| Composition examples | `docs/guide.md` |
| Planned writer | `docs/writer.md` |

Some behavior was tested but missing from `docs/schema.md`. The specs now state it: the marker errors, `ChecksumInvalid`, the error codes of the codecs, unchanged output after some encoding errors, and NaN payloads in binary floats.

## Scenarios without a repository test

A temporary program confirmed these scenarios against the current headers. They need permanent tests in a separate change:

- `field-boundaries`: Match across a join; Marker byte inside the payload; Unreachable width inside the range.
- `container-splitting`: Prefixed child in a slot; Separator inside prefixed content; Marker inside an unquoted element; Escape equal to the marker; Another quote inside an enclosure; Doubled escape before a marker; Markers in the size prefix; Only a separator.
- `frame-parsing`: Error in a partial container.

## Risks / Trade-offs

- A rule may be lost in the move → every section was compared with the specs before the old file was removed, and the file stays in the Git history.
- Resource and performance impact: none, because no code changes.
