# Proposal

## Why

A protocol keeps its framing and header while its payload depends on the message, but a `Frame` describes only one message. An application that receives several message types needs a parser for each, and framing ranges shift with the number of payload fields.

## What Changes

- A `Frame` may hold one `Contents<Content...>` beside its framing fields and `Field`s. It lists the possible messages, of which a received frame carries exactly one. It is one position for `Length` and `Checksum`.
- `Content<MatchPolicy, Fields...>` describes one message as a sequence of `Field`s, possibly empty. Existing boundary rules apply to them.
- Match policies select a `Content` by header fields that precede `Contents`: `match::Equals<ID, Value>`, `match::All<...>`, and `match::Always`.
- The first matching `Content` is parsed, without falling back to another. No match returns the new error `ContentUnknown`.
- A `Content` that an earlier one always shadows is rejected at compile time.
- `Contents` stores only the active message, without the heap.
- `process<...>()` may narrow the list to the expected responses.
- The callback receives the selected message with its header. They cannot share an ID.

A `Frame` without `Contents` behaves as before, and `Parser` is still constructed from a frame and a callback.

**Out of scope:** the writer; requests, timeouts, and retries; several messages in one frame; matching on fields inside `Content`; alternatives ("or") in a match policy; AT replies without a common prefix, such as `OK`.

## Capabilities

### New Capabilities

- `content-selection`: match policies, selection order, shadowing, and narrowing.

### Modified Capabilities

- `schema-model`: `Contents` as a frame member, and IDs.
- `framing-fields`: ranges that cover `Contents`.
- `field-boundaries`: ends of fields inside `Content`.
- `frame-parsing`: callback, delivery, and errors.
- `frame-data-access`: reading header and content fields.

## Impact

Public headers for the schema, checks, parser, frame data, and errors; tests; `README.md`.
