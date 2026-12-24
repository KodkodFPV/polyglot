# Tasks

In every Red task, run the new tests and confirm that they fail for the expected reason before starting the Green task. New test files are added to `CMakeLists.txt`, and new `compile_fail` cases to `cmake/CompileChecks.cmake`.

## 1. Preparation without behavior changes

- [x] 1.1 Rename `detail::Content` to `detail::Extent` and `traits::Content` to `traits::ContentSize`; verify that the build has zero warnings and all existing tests pass
- [x] 1.2 Give `Parser::region()` its boundary as a template argument and its offset as a parameter; verify that all existing tests pass unchanged

## 2. Declarations

- [x] 2.1 Red: add static assertions for the `[compile-check]` scenarios of `Contents`, `Content`, and the match policies (empty lists, missing policy, framing field in a message, `Contents` as an element, shared storage, partial overlap), and `compile_fail` cases for a message outside contents, a duplicate ID in a message, a repeated field in `match::All`, a repeated key, a general key before a specific one, and `match::Always` before another message
- [x] 2.2 Green: add `schema/policy/match.hpp`, `Content`, and `Contents` with their local checks, and accept `Contents` as a `Frame` member; verify that the tests of 2.1 pass and every new header compiles on its own

## 3. Structure checks and boundaries

- [x] 3.1 Red: add `compile_fail` cases for two `Contents`, a frame that could be empty, an ID shared by a header and a message, an unknown key field, a key that exists only inside a message, a key after the contents, a key without a comparable value, and an impossible value for a `Value` and for an `Enum`; add a static assertion for an ID shared by two messages
- [x] 3.2 Green: add these checks to `check::validate_structure`; verify that the tests of 3.1 pass
- [x] 3.3 Red: add static assertions for `traits::message_boundary` (end from a covering `Length`, from a marker, from the field itself, and a reserved suffix that spans the message and the frame fields after it), and `compile_fail` cases for a message without a boundary, a message too large for the length, a terminator in a message that contains a scanned marker, and an open-ended header field before `Contents`
- [x] 3.4 Green: add `traits::message_boundary`, a wire size of `Contents` that is never exact, and the boundary, scan, and `Length` capacity checks for each message; verify that the tests of 3.3 pass

## 4. Reading a message

- [x] 4.1 Red: add tests to `tests/frame_data.cpp` that read header and message fields through one `FrameData<Frame, Content>`, and static assertions that an ID of another message does not compile
- [x] 4.2 Green: add the message parameter to `FrameData`; verify that the tests of 4.1 pass and the existing callbacks compile unchanged

## 5. Parsing and delivery

- [x] 5.1 Red: add `tests/parser_contents.cpp` with the parsing scenarios of `content-selection` (key selects the message, first match wins, no fallback, text key, two header fields, unlisted key, unlisted enum key, unknown message delivered with `match::Always`), and a `compile_fail` case for a callback that misses a message
- [x] 5.2 Green: append `err::ID::ContentUnknown`, add the selection of a message, the walk over its fields, and the delivery to the callback; verify that the tests of 5.1 pass
- [x] 5.3 Add tests for every split of a frame, messages with different field counts, a message without fields, a message between a header and a stop, an overload per message, and an omitted leaf after a present one; verify that they pass, and that each fails when the rule it protects is broken in a temporary copy of the library
- [x] 5.4 Add tests for the parsing scenarios of "Fields inside a message" and "Header fields before contents", including a stop byte inside a message that ends itself; verify them in the same way as 5.3

## 6. Documentation and integration

- [x] 6.1 Describe `Contents`, the match policies, and `ContentUnknown` in `README.md`; verify that its example compiles and runs as written
- [x] 6.2 Compare every scenario in `specs/` with the tests and verify that each one has a test or a static assertion
- [x] 6.3 Run the full verification harness from `AGENTS.md`: a build with zero warnings, all tests including `compile_fail`, and the strict spec gate

## 7. Findings of the independent review

- [x] 7.1 Red: add `compile_fail` cases for a floating-point key and for a key of a class type, and a static assertion for keys `-1` and `4294967295u` of one 64-bit field
- [x] 7.2 Green: accept only integral and enumeration keys, and compare integral keys by value; verify that the tests of 7.1 pass
- [x] 7.3 Protect the checks of each message: add `compile_fail` cases for a scanned terminator in a later message field and for a length that covers a header field and a message, and static assertions for a terminator before the open-ended field, a terminator before `Contents`, and a length that covers only the header; verify that each fails when its rule is broken in a temporary copy of the library
- [x] 7.4 State in `README.md` that a message must not reuse an ID of its frame, and how long its `FrameData` may be used
- [x] 7.5 Run the full verification harness from `AGENTS.md`

## Workflow follow-up

- Run a fresh read-only review with the `sdd-change-review` skill, and fix its Critical and High findings as new tasks.
- Open a pull request to `main`. After approval, archive the change as the last commit and merge with a merge commit.
