# Planned writer

These are design notes, not a contract. The [specifications](../openspec/specs/) describe only behavior that exists. When the writer is proposed as an OpenSpec change, its rules move there and this file is removed.

The writer will use the same schema and write into caller-owned storage. It must emit everything the schema declares, satisfy the same slot and count rules, and calculate length and checksum over physical wire ranges. A field that precedes the bytes it covers can be reserved and filled later. The application should be able to pass `Bytes` content or fill it in place, and receive the number of bytes written or an error.

It must reject a state that has no valid representation instead of dropping bytes, changing counts, or adding padding. One such state is a delimited list with exactly one omitted position, because empty content means zero positions.

The concrete API and the choice among several valid representations are still open.
