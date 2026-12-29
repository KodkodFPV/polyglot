# Tasks

Names in quotes are requirements or scenarios of the delta specs.

- Existing expectations change only where the delta specs or "Changed results" in `design.md` say so. Any other difference is a defect of the new code.
- A scenario that ends with "rejected at compile time" is a case in `tests/compile_fail`, registered in `cmake/CompileChecks.cmake` with its diagnostic.
- A Red task is done when its tests fail for the expected reason. A Green task is done when its new tests and all earlier ones pass. Run them in parallel, as `AGENTS.md` says.

## 1. Start

- [x] 1.1 Create the branch from `main` after `add-writer` is archived and merged; verify that the whole Verification Harness of `AGENTS.md` passes before the first edit
- [x] 1.2 Copy the headers of this commit to the build directory as the old parser for 8.1, and measure lines, code size, and time as the baseline for 8.2; verify that a program can include the copy

## 2. Name and slots

- [x] 2.1 Rename `size::to_region_end` to `size::implicit` in headers, tests, diagnostics, and `README.md`; verify that all tests pass and that no other expectation changed
- [x] 2.2 Rewrite the tests that use `split::fixed`: a `fixed` element gets `split::implicit`, any other one a tuple with `size::fixed<N>`, or a prefix if it is `quotable`; verify that they pass with the same inputs and values while the policy still exists
- [x] 2.3 Remove `split::fixed` from the schema, its traits, `check`, the parser, the writer, and `README.md`; verify that a search finds no use of it and that all tests pass

## 3. Containers that end themselves

- [x] 3.1 Red: add parser tests for "Open and closed elements", "Tuple behind its last member", "Suffix of a tuple", "Fixed count", "Marker byte in a list of a fixed count", "Bytes after the last member", "Bytes behind a closed tuple", "Unused byte", and "At most one open element"; add `compile_fail` cases for "Container with an open member", "Delimited container without an end", and "Open element"; verify that they fail
- [x] 3.2 Green: add the trait `is_open`, let the known width of a field use it, end a tuple and a list of a fixed count behind their last element, and report unused bytes where the content is known; verify that the new tests pass
- [x] 3.3 Extend `tests/writer_round_trip.cpp` with a list of records of different lengths and a list of a fixed count; verify that both are read back
- [x] 3.4 Describe `size::implicit`, records of different lengths, and lists of a fixed count in `README.md`; verify that the examples compile and give the printed results

## 4. Widths

- [x] 4.1 Red: add `compile_fail` cases for "Open member of a known content" and "Member wider than the container", a static assertion for "Width between the limits", and a parser test for "Open members with separators"; verify that those which the old check does not cover fail
- [x] 4.2 Green: replace the exact widths by the two checks of "Content of a fixed size", and delete `accepts`, `fits`, `member_width`, and `content_width`; verify that 28 of the 30 cases about widths are still rejected, and that the other two are static assertions now
- [x] 4.3 Rewrite the scenarios of "Written content of a fixed size" in `tests/writer_width.cpp`; verify that they pass

## 5. Closing markers

- [x] 5.1 Red: add parser tests for "Nested lists", "Closing marker inside an inner enclosure", "Closing marker inside a record", "Bytes before the closing marker", "Error in a partial enclosure", and quotes with `Escape == Close` around a list; add a writer test for "Text in two enclosures" and a `compile_fail` case for "Separator equal to the closing marker"; verify that they fail
- [x] 5.2 Green: parse `quoted` like `terminated` with an opening marker, let the reader hold the escape, and delete `take_enclosure` and `set_quote`; verify that the new tests pass
- [x] 5.3 Show a tuple in brackets with a quoted text in the section "Quotes" of `README.md`, and remove the limit about quotes in quotes; verify that the example compiles and gives the printed result

## 6. Fields behind an open element

- [x] 6.1 Red: add parser tests for "Containers before reserved fields", "Empty positions before reserved fields", "Marker in a reserved field", "Separator at the start of a reserved field", and "Reserved field before the marker", each also with every prefix of the input; verify that they fail
- [x] 6.2 Green: search only for the end of an unquoted element and of an implicit list with a variable count, end a `delimited` container where no separator follows, and delete `find_place`, `behind`, and the look ahead; verify that the new tests pass
- [x] 6.3 Say in `README.md` how the end is found without a `length`, and that binary data or a binary checksum before a marker needs one; verify against the tests of 6.1

## 7. Checks of sequences

- [x] 7.1 Red: add a `compile_fail` case for "Marker that starts with the end of a list"; turn the cases that the delta specs no longer reject into static assertions of valid schemas; verify that they fail
- [x] 7.2 Green: compare separators and ends only with the element at the position, and delete `traits/openings.hpp` and `traits/first_members.hpp`; verify that the new tests pass and that no header includes them

## 8. Integration

- [x] 8.1 Compare the old and the new parser with a fixed seed, on random valid frames of every element, size policy, split policy, and quote that both accept, and on random bytes; verify that every difference belongs to "Changed results", and add it there if the user agrees
- [x] 8.2 Measure lines, code size, and time against 1.2 with GCC at `-O2` and `-Os`; verify that `design.md` holds the results, and tell the user about any growth
- [x] 8.3 Run the whole Verification Harness of `AGENTS.md`; verify zero warnings, that all tests pass, that every example of `README.md` compiles, and that `openspec validate --all --strict --json` reports no failure

## 9. After the review

- [x] 9.1 Red: extend `tests/parser_reserved.cpp` with an empty last member of an implicit tuple in a delimited position: a text, a number, and an `enumeration` with an empty case; verify that they fail
- [x] 9.2 Green: let the reader remember whether it stands at a delimited position, instead of comparing reserved counts; verify that the new tests pass
- [x] 9.3 Red and green: a complete outer end decides although a separator that starts with it is incomplete; verify with a separator `;;` before `stop<';'>`, and with one behind an unquoted `quotable` list
- [x] 9.4 Red and green: a list whose content takes no bytes has no positions, and its first element is cleared; verify with an `enumeration` with an empty case, and state the rule in "Empty positions before reserved fields"
- [x] 9.5 Add the `compile_fail` case for "Case that starts with the end of a list", limit "Complete container content" to open containers, and complete "Changed results"; verify with the tests of these errors
- [x] 9.6 Run the whole Verification Harness of `AGENTS.md` again, and repeat the comparison of 8.1; verify that its differences did not grow

- [x] 9.7 State three exceptions in the specs: a doubled marker behind the last member of an implicit tuple, a `quotable` list of a fixed count, and the closing marker of a `quotable` container; verify each with a parser test

- [x] 9.8 Red and green: report an invalid value at once if the separator and a longer end leave it the same bytes; name an open element, the ends of a `quotable` container, and a list that is cut out correctly in the specs; verify with tests for both and with the strict validation

## Workflow follow-up

- Fresh read-only review with the `sdd-change-review` skill, then the pull request, and the archive after its approval.
