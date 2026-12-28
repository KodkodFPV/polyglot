# Tasks

Each group adds one part of the writer with its tests, its `compile_fail` cases, and its part of `README.md`. Names in quotes are requirements or scenarios of the delta specs.

- Existing headers, tests, and `compile_fail` cases stay as they are, except where a task names them.
- A scenario that ends with "compilation fails" is a case in `tests/compile_fail/writer.cpp`, registered in `cmake/CompileChecks.cmake` with its diagnostic. Every such diagnostic starts with `writer:`, except where the schema check rejects the frame.
- A Red task is done when its tests fail for the expected reason: a missing header or function, a wrong result, or a diagnostic that does not appear.
- A Green task is done when its new tests and all earlier ones pass. Run them in parallel, as `AGENTS.md` says.

## 1. Frames of plain fields

- [x] 1.1 Red: add `tests/writer_frame.cpp` for "One written frame per call", "Callback for every frame", "Callback without fill", "Second fill", "Buffer inside the callback", "Content too large for the prefix", and "Errors of a writer call"; add `tests/writer_value.cpp` for "Integer literal", "Integer that does not fit", and "Sources of a text"; list both in `CMakeLists.txt`; verify that the build fails because `polyglot/writer.hpp` is missing
- [x] 1.2 Red: add `compile_fail` cases for "Missing field", "Repeated field", "Unknown field", "Narrowing floating-point value", "Stored result of set", "Schema that the parser rejects", and "Unsuitable writer callback"; verify that they fail
- [x] 1.3 Green: add `writer.hpp`, `writer/output.hpp`, `writer/value.hpp`, `writer/size.hpp`, and `writer/container.hpp` with `set`, for fields directly in the frame with every size policy except quotes, and for `start`, `stop`, and `delimiter`; verify that the tests of 1.1 and 1.2 pass and that nothing in `writer/` calls a codec
- [x] 1.4 Let `AGENTS.md` say how the writer is built instead of calling its API undecided; verify that no other document calls it undecided

## 2. Length and checksum

- [x] 2.1 Red: add `tests/writer_length.cpp` for "Calculated length and checksum" and list it in `CMakeLists.txt`; verify that it fails
- [x] 2.2 Green: leave room for both fields and fill them at the end of `fill`, first `length` and then `checksum`; verify that the new tests pass
- [x] 2.3 Replace the status note in `README.md`, and add a section "Write a frame" with the frame of "Parse a frame", the results of `process()`, and who owns the buffer; verify that the example compiles and runs as printed

## 3. Tuples

- [x] 3.1 Red: add `tests/writer_tuple.cpp` for "Tuple in a tuple", "Fields in another order", "Separators and a terminator", "Separator in a value without quotes", "Empty value without quotes", "Omitted member", and "Optional value", and list it in `CMakeLists.txt`; add `compile_fail` cases for "Missing member" and for both parts of "Position that cannot be omitted"; verify that all of them fail
- [x] 3.2 Green: write the members of a tuple in the order of the schema, with separators and omitted positions; verify that the new tests pass
- [x] 3.3 Describe nested `set` and `std::nullopt` in `README.md`, and that the writer does not search values for separators; verify that the example compiles and gives the printed frame

## 4. Quotes and escapes

- [x] 4.1 Red: add `tests/writer_quoted.cpp` for "Choice between two quotes", "Omitted quoted element", "Different markers", "Escaped bytes", "Marker and escape in a text", "Opening marker in a text", "Escape equal to the marker", and "Quotes without an escape", and list it in `CMakeLists.txt`; add `compile_fail` cases for "Quoted element without named quotes" and for both parts of "Quotes that the schema does not list"; verify that all of them fail
- [x] 4.2 Green: write the markers of the named quotes, keep the innermost open ones in `output`, and add the escapes of a text in place; verify that the new tests pass, also with an output that has room for exactly the escaped text, and with one byte less
- [x] 4.3 Describe `set<Id, Quote>` in the section "Quotes" of `README.md`; verify that the example compiles and gives the printed frame

## 5. Lists

- [x] 5.1 Red: add `tests/writer_list.cpp` for "Range of numbers", "Function with a loop", "Named function", "Empty list", "List of tuples", "List in each element", "Number of appended elements", "Omitted element", "Omitted container", "Prefix of a list", "Buffer reused for each element", and "Fill stopped by an exception", and list it in `CMakeLists.txt`; verify that it fails
- [x] 5.2 Red: extend `tests/writer_quoted.cpp` with "Quotes of a container", "Quotes of an element", "Enclosure around a list", "Text in an enclosed list", and "Escape behind a prefix"; add `compile_fail` cases for "Incomplete element", "Range of structures", and "Range for quoted elements"; verify that all of them fail
- [x] 5.3 Green: add `list_builder` and both sources of a list to `writer/container.hpp`, and mark the frame as complete only at the end of `fill`; verify that the new tests pass
- [x] 5.4 Describe both sources of a list in `README.md`, with a named function that takes `list_builder<List>&` and names quotes in `append`; verify that the example compiles and gives the printed frame

## 6. Widths that the schema fixes

- [x] 6.1 Red: add `tests/writer_width.cpp` for "Widths fixed by the schema" and "Sole element in a slot", with a text that has an escape and must be padded, and list it in `CMakeLists.txt`; verify that it fails
- [x] 6.2 Green: pass the width as a template parameter, calculated with `check::member_width` and `check::content_width`, and add the second parameter of `list_builder`; verify that the new tests pass

## 7. Messages

- [x] 7.1 Red: add `tests/writer_contents.cpp` for "Message by its type", "Overload for each message", "Key of two fields", "Message without conditions", "Message without fields to give", and "Header of another message", and list it in `CMakeLists.txt`; add `compile_fail` cases for "Message of another frame", "Missing message name", and "Key given by the callback"; verify that all of them fail
- [x] 7.2 Green: add `process<Message>` and `frame_builder<Frame, Message>`, and write the key from the match policy; verify that the new tests pass
- [x] 7.3 Describe `process<Message>` in the section "Handle different messages" of `README.md`; verify that the example compiles and gives the printed frame

## 8. Integration

- [x] 8.1 Add `tests/writer_round_trip.cpp` for "One schema for both directions" and list it in `CMakeLists.txt`: with a fixed seed, write random values into several frames that together cover every element, size policy, split policy, and framing field, parse the result, and compare the values; write each frame also into an output of exactly its size and into a shorter one; verify that it passes in less than a second for each frame
- [x] 8.2 Add a writer for each frame of `composition_examples` to `tests/compile_check.cpp`; verify that the build passes
- [x] 8.3 Measure code size and time of the frame from `design.md` with GCC at `-O2` and `-Os`; verify that the table in `design.md` holds the results of the final code, and tell the user about any growth
- [x] 8.4 Run the whole Verification Harness of `AGENTS.md`; verify zero warnings, that all tests pass, that no existing test file differs except `tests/compile_check.cpp`, and that `openspec validate --all --strict --json` reports no failure

## 9. After the review

- [x] 9.1 Red: extend `tests/writer_list.cpp` with a list function that catches an exception of `append`, also inside an inner list and with quotes, and with a range that is longer than `MaxNum` and counts its reads; add a `compile_fail` case for quotes that the schema does not list together with `std::nullopt`; verify that all of them fail
- [x] 9.2 Green: let `output` count the parts of a frame that are started but not finished, stop reading a range behind `MaxNum`, and test the named quotes of an omitted position as well; verify that the new tests pass
- [x] 9.3 Complete the proofs of three scenarios: a frame with every framing field in "One schema for both directions", `std::nullopt` for a field of the frame in "Position that cannot be omitted", and a frame with a message in "Unknown field"; verify that they pass
- [x] 9.4 Name the errors of a value, of `bytes`, and of a prefix correctly in `README.md`, and say that a result of `set` must not be stored or returned; verify against the tests of these errors
- [x] 9.5 Run the whole Verification Harness of `AGENTS.md` again; verify zero warnings, that all tests pass, and that `openspec validate --all --strict --json` reports no failure

## 10. Rules settled after the review

- [x] 10.1 Red: extend `tests/writer_width.cpp` with "Integer with a prefix in a slot", the same with a terminator and with quotes, and "Only member of a known size", also for a list; verify that they fail
- [x] 10.2 Green: pass the remaining width on to a value whose codec has an `encoded_size`, and give the only position of a delimited container its known width; verify that the new tests pass
- [x] 10.3 Red: extend `tests/writer_tuple.cpp` and `tests/writer_list.cpp` with "Only position omitted"; verify that they fail
- [x] 10.4 Green: return `container_invalid_count` for an only position that is omitted; verify that the new tests pass
- [x] 10.5 Red: extend `tests/writer_contents.cpp` with "Quotes of a key", for a `quoted` and a `quotable` key and for a key of several fields; add `compile_fail` cases for every part of "Quotes without a value" and for quotes that are named twice; verify that all of them fail
- [x] 10.6 Green: accept `set<Id, Quote>()` for a key, and join its quotes with the value of the match policy; describe it in `README.md`; verify that the new tests pass and that the example gives the printed frame
- [x] 10.7 Red: extend `tests/writer_value.cpp` with "Character for a number", also for a character that does not fit; verify that it fails
- [x] 10.8 Green: compare the numbers of integers and characters in one way; verify that the new tests pass, also with GCC and `-funsigned-char`
- [x] 10.9 Add tests for "Text that ends like a longer closing marker" and "Prefix equal to a terminator", which describe the present behavior, and state both limits in `README.md`; verify that the tests pass
- [x] 10.10 Run the whole Verification Harness of `AGENTS.md` again, and measure code size and time as in 8.3; verify zero warnings, that all tests pass, that `openspec validate --all --strict --json` reports no failure, and that `design.md` holds the new numbers

## 11. Less mirroring of the parser

- [x] 11.1 Without new behavior: pass split policies as template arguments, move `set` and the checks of its results to `writer/given.hpp`, move the key and the message to `frame_builder` and remove `writer/match.hpp`, and state the sequences that need an escape once, in `size::active_quote`; verify that all tests pass unchanged, that random schemas give the same bytes as before, and that neither the parser nor the writer gets larger

## 12. After the second review

- [x] 12.1 Red: add tests for a text codec that fills its field itself, with and without an `encoded_size`, and for the error of a text that is too long and has a wrong character; add a use of an application type whose namespace has its own `convert` to `tests/compile_check.cpp`; add a `compile_fail` case for a string literal as the source of a list; verify that all of them fail
- [x] 12.2 Green: encode a text like every other value unless quotes with an escape are open, qualify the call of `convert`, and reject a string literal as a list; verify that the new tests pass
- [x] 12.3 State in the specs and in `README.md`: the other conflicts that the writer does not search for, that a value must not stand in the output, that `fill` must not be called inside the function of a list, which binary member of a delimited container cannot be written, and when a function takes `auto&`; verify each statement with a test or an existing one
- [x] 12.4 Run the whole Verification Harness of `AGENTS.md` again, and measure code size and time as in 8.3; verify zero warnings, that all tests pass, that `openspec validate --all --strict --json` reports no failure, and that `design.md` holds the new numbers

## 13. No state between the calls of `fill`

- [x] 13.1 Create the `output` inside `fill`, and record the result in its last step, instead of counting the open parts of a frame; remove the two tests of an exception that a list function catches, and state in the spec and in `README.md` that it must not; verify that all other tests pass unchanged, and that `design.md` holds the new numbers

## 14. The callback returns the frame

- [x] 14.1 Red: let every callback of the tests return the result of `fill`; add a test for "Error of the callback" and `compile_fail` cases for both parts of "Callback without fill"; remove the tests of exceptions, because callbacks throw none, and of a second `fill`; verify that the build fails
- [x] 14.2 Green: let `fill` return the frame and `process` return the result of the callback; describe it in `README.md`; verify that all tests pass, that random schemas give the same bytes as before, and that `design.md` holds the new numbers

## 15. Names

- [x] 15.1 Rename `writer/size.hpp` and `parser/size.hpp` to `size_policy.hpp`, because each function in them belongs to one size policy; verify that all tests pass and that nothing names the old files
- [x] 15.2 Remove `writer/value.hpp`, which held four different things: move the conversion of a value to `given.hpp`, escapes to `output`, and the content of a value to `container.hpp`, and let `bytes` declare its `value_type`; verify that all tests pass unchanged

## 16. Known widths belong to the schema

- [x] 16.1 Red: add `compile_fail` cases for the three rejected scenarios of "Widths that the schema fixes"; verify that they fail
- [x] 16.2 Green: reject `to_region_end` in `check` where the width is known, and state the widths in the schemas of the tests; verify that all other tests pass unchanged
- [x] 16.3 Remove the width parameters from the writer, and move `list_builder` and the content of a list to `writer/list.hpp`; reduce `tests/writer_width.cpp` to the new rule; verify that all tests pass and that the measured frame does not get larger
- [x] 16.4 State the rule in `README.md` and in `design.md`; verify that the examples compile

## Workflow follow-up

- Run a fresh read-only review with the `sdd-change-review` skill.
- Open the pull request, and archive the change as the last commit after approval.
