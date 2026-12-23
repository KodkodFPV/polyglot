# Proposal

## Why

The parsing contract lives in one hand-maintained document, `docs/schema.md`. OpenSpec needs that contract as living specs, so that later changes can be proposed, reviewed, and validated as deltas. The recursive schema migration is complete, so the contract is stable enough to move at once.

## What Changes

- Import every rule of `docs/schema.md` into eight capabilities under `openspec/specs/`.
- Remove `docs/schema.md`. The specs become the only description of schema, parsing, and codec behavior.
- Move the composition examples to `docs/guide.md` and the notes on the planned writer to `docs/writer.md`.
- Point `README.md`, `docs/guide.md`, and `AGENTS.md` at the specs, and add the OpenSpec workflow to `AGENTS.md`.

The specs describe behavior that already exists. No library behavior changes.

**Out of scope:** library code, tests, the writer and its API, protocol-specific layers.

## Capabilities

### New Capabilities

- `schema-model`: frames, fields, elements, local IDs, composition, and compile-time validation.
- `field-boundaries`: size policies, permitted regions, `ToRegionEnd`, terminator conflicts, and known sizes.
- `container-splitting`: split policies, enclosures, positions, omissions, and counts.
- `framing-fields`: markers, `Length`, `Checksum`, and their ranges.
- `enum-matching`: matching value bytes against preset cases.
- `value-codecs`: the codec contract and the binary and ASCII codecs.
- `frame-parsing`: the parser call, partial input, errors, and the callback.
- `frame-data-access`: reading a parsed frame by local ID and index.

### Modified Capabilities

None.

## Impact

Documentation and project workflow only. The public headers, the tests, and the CMake targets do not change.
