# Tasks

In every Red task, run the new tests and confirm that they fail for the expected reason before starting the Green task. New `compile_fail` cases are added to `cmake/CompileChecks.cmake`. Scenario names refer to `specs/`.

## 1. Unused dependency

- [x] 1.1 Remove `elib` from `CMakeLists.txt` and require CMake 3.24 again; verify that a fresh configure does not download it, and that the build has zero warnings and all tests pass

## 2. `encode` contract

- [x] 2.1 Red: change the codec tests to the new result of `encode`, and add tests for "Spare output bytes", "Output that is too short", and "Encoded size"; add static assertions to `tests/compile_check.cpp` for "Provided codecs" and "ASCII codecs"
- [x] 2.2 Green: change `concepts::codec_value` and every codec, remove the zero filling from `encode`, and declare `encoded_size` in the binary codecs; verify that the tests of 2.1 pass

## 3. Numbers in ASCII

- [x] 3.1 Red: add tests for every scenario of "Minimum width" with all four codecs, including a negative and a prefixed number, and static assertions for "Field narrower than the number"; add a `compile_fail` case for a `Width` of 0
- [x] 3.2 Green: add `codec/ascii_zeros.hpp`, the `Width` parameter, and the new `accepts_size`, and replace `ZeroPadding` and its uses in the tests; verify that the tests of 3.1 pass
- [x] 3.3 Red: add tests for "Hexadecimal input", "ASCII binary integers", and "ASCII binary digits", including the smallest and largest value of each signed type
- [x] 3.4 Green: decode hexadecimal numbers without a buffer, let `binary` accept fewer digits and zero bytes after them, and give it `max_value`; verify that the tests of 3.3 pass

## 4. Text

- [x] 4.1 Red: add tests for "Empty text" and "Enclosed empty text"
- [x] 4.2 Green: let `text` accept an empty value; verify that the tests of 4.1 pass

## 5. Doubled escape

- [x] 5.1 Red: turn the test "parser quoted has no escape for the escape" into "Escaped escape before the closing marker", and add tests for "Escaped escape before an escaped marker" and for a multi-byte escape; add a `compile_fail` case for "Marker that starts with the doubled escape" and a static assertion for "Escape equal to the marker"
- [x] 5.2 Green: consume the doubled escape in `find_enclosure()` and reject such a marker in `split::quote`; verify that the tests of 5.1 pass
- [x] 5.3 Red: give every `quote` in the tests a closing marker, and add tests for "Different markers", "Markers of different widths", "Opening marker inside an enclosure", and "Opening marker in the text"; add `compile_fail` cases for each empty marker and for one opening marker with two closing ones
- [x] 5.4 Green: change `quote` to `quote<Open, Close, Escape>`, and use both markers in `find_enclosure()`, `parse_position()`, and the wire sizes; verify that the tests of 5.3 pass

## 6. Escaped text

- [ ] 6.1 Red: add `tests/codec_ascii_escaped_text.cpp` with every scenario of "Escaped text" and "Reading an escaped text", and add a text that holds the other quote, which stays without an escape
- [ ] 6.2 Green: add `codec::active_quote`, `escaped_view`, and `escaped_text`; verify that the tests of 6.1 pass
- [ ] 6.3 Red: add parser tests for every scenario of "Quote of an escaped text", for an inner enclosure inside an outer one, and for a field of a message
- [ ] 6.4 Green: give `split::quote` its static `active_quote`, return the open quote from `find_enclosure()`, and add `detail::set_quote()` at the two places named in `design.md`; verify that the tests of 6.3 pass
- [ ] 6.5 Describe `escaped_text`, `copy_to()`, and the doubled escape in `README.md`; verify that the examples compile and run as written

## 7. Message IDs

- [ ] 7.1 Red: give every `content` in the tests an ID, and add tests for "Message IDs" and "Message ID"; add `compile_fail` cases for a duplicate ID and for IDs of different types, and static assertions for the compile-check scenarios
- [ ] 7.2 Green: add the ID to `content` and its traits, check the IDs in `contents`, and publish `id` in `frame_data`; verify that the tests of 7.1 pass
- [ ] 7.3 Update the messages in `README.md`, and show how a callback compares `data.id` with the message it expects; verify that the examples compile and run as written

## 8. Integration

- [ ] 8.1 Add the frame of `design.md` to `tests/compile_check.cpp` and to a parser test with every split of the frame; verify that each prefix returns `frame_not_ready` and the last call delivers the values
- [ ] 8.2 Compare every scenario in `specs/` with the tests, and verify that each one has a test or a static assertion
- [ ] 8.3 Verify that the new tests fail when the rule they protect is broken in a temporary copy of the library: the doubled escape, the reset of the quote, the quote of an inner enclosure, the place of the zeros after a sign, and the uniqueness of message IDs
- [ ] 8.4 Run the full verification harness from `AGENTS.md`: a build with zero warnings, all tests including `compile_fail`, and the strict spec gate

## Workflow follow-up

- Run a fresh read-only review with the `sdd-change-review` skill, and fix its Critical and High findings as new tasks.
- Open a pull request to `main`. After approval, archive the change as the last commit of the branch, before the merge, and merge with a merge commit.
