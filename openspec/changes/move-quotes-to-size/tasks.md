# Tasks

In every Red task, run the new tests and confirm that they fail for the expected reason before starting the Green task. New `compile_fail` cases are added to `cmake/CompileChecks.cmake`. Scenario names refer to `specs/`.

Groups 1 to 6 are implemented and committed. They name scenarios and functions as they were then; group 9 moves the enclosures of group 5 to the new model.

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

## 4. Empty text

- [x] 4.1 Red: add tests for "Empty text" and "Enclosed empty text"
- [x] 4.2 Green: let `text` accept an empty value; verify that the tests of 4.1 pass

## 5. Closing marker and doubled escape

- [x] 5.1 Red: turn the test "parser quoted has no escape for the escape" into "Escaped escape before the closing marker", and add tests for "Escaped escape before an escaped marker" and for a multi-byte escape; add a `compile_fail` case for "Marker that starts with the doubled escape" and a static assertion for "Escape equal to the marker"
- [x] 5.2 Green: consume the doubled escape in `find_enclosure()` and reject such a marker in `split::quote`; verify that the tests of 5.1 pass
- [x] 5.3 Red: give every `quote` in the tests a closing marker, and add tests for "Different markers", "Markers of different widths", "Opening marker inside an enclosure", and "Opening marker in the text"; add `compile_fail` cases for each empty marker and for one opening marker with two closing ones
- [x] 5.4 Green: change `quote` to `quote<Open, Close, Escape>`, and use both markers in `find_enclosure()`, `parse_position()`, and the wire sizes; verify that the tests of 5.3 pass

## 6. Text without escapes

- [x] 6.1 Red: add tests for every scenario of "Text results" and "Escapes in a text", for multi-byte markers and escapes, for padding inside an enclosure, and for nested containers
- [x] 6.2 Green: keep the quote in every text, set it with `set_quote()` in `parse_position()`, share the search for escapes in `parser/quote.hpp`, and add `get` with an output to `frame_data`; verify that the tests of 6.1 pass

## 7. Quoted size

- [x] 7.1 Red: add `tests/parser_enclosure.cpp` with the scenarios of "Quoted size", "Interior of an enclosure", "Opening marker", "Closing marker", and "End of an enclosure" that use `quoted` fields, members of a message, implicit containers, and fixed slots, and with `quotable` slots; add `compile_fail` cases for "Quote declarations" and "No independent end"
- [x] 7.2 Green: add `size::quote`, `size::quoted`, and `size::quotable`, their `find_extent()` overloads, wire sizes, and the quote of an `extent`, and call `set_quote()` in `process()`; verify that the tests of 7.1 pass
- [x] 7.3 Red: add tests for "Incomplete enclosure" with `quoted` fields, with every split of a frame, for multi-byte markers and escapes, and for an escape equal to the marker
- [x] 7.4 Green: let the search for an enclosure wait for input that can change its result; verify that the tests of 7.3 pass

## 8. Ends of fields and implicit containers

- [x] 8.1 Red: add tests for "Ends inside a container", "End of a container", "Terminated size", "Marker search", and "Complete container content" that use `implicit` and `fixed` containers, and for `quotable` fields before a `stop`, with every split of a frame; leave out schemas that the checks still reject
- [x] 8.2 Green: add `ending`, pass the chain through the regions of `process_field()`, `find_extent()`, and `parse_position()` for `implicit` and `fixed`, and search for the first ending in `to_region_end`; containers with a `delimited` or `quoted` split keep cutting their content first until group 9; verify that the tests of 8.1 pass

## 9. Delimited containers and removal of `split::quoted`

- [x] 9.1 Red: move the tests of `split::quoted` to `size::quoted` and `size::quotable` by the table in `design.md`, change the tests of `delimited` to the scenarios of "Delimited split", "Omitted positions", and "Matched size", and add those of "Enclosed empty positions", "Quoted containers", "Quotable size", and "Enclosures and outer boundaries", and the remaining ones of group 8
- [x] 9.2 Green: use one order for all positions in `parse_position()` for `delimited`, and lift the separator check for containers that may be enclosed; verify that the tests of 9.1 pass, and that every valid frame in the moved tests keeps its result, except where the specs change it
- [x] 9.3 Remove `split::quoted`, `split::quote`, their traits, and `parse_position()` for them; verify that the library and the tests no longer name them and that all tests pass

## 10. Schema checks

- [x] 10.1 Red: change the `compile_fail` cases and static assertions to "to_region_end in implicit tuples", "Separator conflicts", "Known widths", and "Cases and surrounding sequences", and add parser tests for the schemas that become valid: "Same terminator at two levels", "Separator contains the own terminator", "Element terminator equals the separator", "Separator inside a matched case", and "Terminator in a message contains a scanned marker"
- [x] 10.2 Green: check conflicts along the chain of endings, and remove the checks of terminators against outer sequences; verify that the tests of 10.1 pass

## 11. Integration

- [x] 11.1 Describe quoted fields, the ends of elements, `get` with a buffer, and the doubled escape in `README.md`; verify that it no longer names `split::quoted`, and that the examples compile and run as written
- [x] 11.2 Add the examples of `design.md` to `tests/compile_check.cpp` and to a parser test with every split of the frame; verify that each prefix returns `frame_not_ready` and the last call delivers the values
- [x] 11.3 Compare every scenario in `specs/` with the tests, and verify that each one has a test or a static assertion
- [x] 11.4 Verify that the new tests fail when the rule they protect is broken in a temporary copy of the library: the wait for a longer marker, escape, or ending, the order of the outer end and the separator, the reserved bytes, and the separator after an enclosure
- [x] 11.5 Run the full verification harness from `AGENTS.md`: a build with zero warnings, all tests including `compile_fail`, and the strict spec gate

## 12. Findings of the review

- [x] 12.1 Red: add tests for "Enclosure before reserved bytes", "Enclosure of a first member", "Terminator that starts the marker", "Neighbouring enclosures with a doubled marker", and "End behind reserved bytes", and `compile_fail` cases for "Marker of a first member", "End that starts with a separator and a marker", and "Case of a first member"
- [x] 12.2 Green: test for an opening marker before every end where a position may start, follow the first members of nested containers in the parser and in the checks; verify that the tests of 12.1 pass
- [x] 12.3 Bring "Error causes" in line with the errors behind an enclosure, and describe the limits of an end behind reserved bytes in the specs and in the risks
- [x] 12.4 Verify that the new tests fail when each new rule is broken in a temporary copy, and run the full verification harness again

## 13. One path for fields and containers

- [x] 13.1 Replace `find_extent()`, `process_extent()`, and `process_open()` with `find_content()` and `parse_region()`, and add a test for the order of `field_invalid_terminator` and the errors of the content; verify that this test also passes before the change, and that both versions of the parser return the same results for all short inputs and for random longer ones
- [x] 13.2 Parse a message with its own `parse_region()`, like an implicit tuple, so that `parser::process()` walks only the fields of the frame, and keep the offsets of the fields local to the call; add a test for a message that leaves no room for the fields behind it; verify that both versions of the parser accept the same frames with the same values, also for frames with messages
- [x] 13.3 Take the ends of message fields from the boundary of `contents` in the schema checks too, and remove `message_boundary`; add `compile_fail` cases for an open-ended field before a variable one, in the message and behind it, and for a separator in front of reserved bytes; verify that these schemas were rejected before the change as well

## 14. A reader instead of regions

This group changes no behavior: the specs and the expected results of all tests stay as they are. Before 14.1, keep a copy of the library outside the repository for the comparison.

- [x] 14.1 Add `traits::openings<Element>` with the markers of an element and of its first members, and use it in `markers_start()` instead of its recursion; add static assertions for a nested first member, for a container with a prefix or an enclosure of its own, and for an element without quotes; verify that all tests pass, including `compile_fail`
- [x] 14.2 Add the class `reader` with the searches of `region.hpp` and `quote.hpp`, `find_place()`, and `find_longest()`; replace `find_content()` with one `parse_sized()` for each size policy, and `parse_region()` with `parse_content()` on a reader; parse the members of a tuple and the fields of a message with one `parse_members()`; remove `region`, `content_extent`, and `opens()`; verify that all tests pass
- [x] 14.3 Verify that the parser and the kept copy return the same results, values, and errors, including `frame_not_ready`, for all short inputs and for random longer ones, with reserved bytes, nested first members, quotes, and messages; run the full verification harness

## 15. Findings of the second review

- [x] 15.1 Red: add tests for "Full list before reserved bytes" and "Marker behind a list of one element", with and without a separator, for an empty list, and for a terminator that starts with the separator and a marker; verify that they fail
- [x] 15.2 Green: test for the opening marker of a next element only if the list has room for one; verify that the tests of 15.1 pass, and that all other results of the comparison of 14.3 stay the same except for full lists
- [x] 15.3 Bring the includes of the headers in line with `AGENTS.md`, and replace the names in `NAMING.md` that no longer exist; run the full verification harness

## Workflow follow-up

- Run a fresh read-only review with the `sdd-change-review` skill, and fix its Critical and High findings as new tasks.
- Open a pull request to `main`. After approval, archive the change as the last commit of the branch, before the merge, and merge with a merge commit.
- While archiving, drop the enclosures from the purpose of `container-splitting`, because a delta cannot change it.
