# Tasks

Names in quotes are requirements or scenarios of the delta specs.

- Existing tests get the new names of the IDs. An expected result changes only where the delta specs change it: an output without room, and the error of the encoder callback.
- A Red task is done when its tests fail for the expected reason. A Green task is done when its new tests and all earlier ones pass.

## 1. Modules

- [x] 1.1 Red: rewrite `tests/error.cpp` for "Numbers of the IDs", "Text of an error", "Every ID as a common code", and "Equal numbers in two modules", over every ID of all five enumerations; verify that it fails
- [x] 1.2 Green: add `error.hpp` in `codec/`, `schema/`, `decoder/`, `encoder/`, and `frame_data/`, and keep `err::id` for now; verify that the tests of 1.1 pass, and that GCC warns in each file if one `case` is removed for a trial

## 2. The common type

- [x] 2.1 Red: change the static assertions in `tests/compile_check.cpp` for "Result types" and "Error of another module", and those in `tests/schema_constraints.cpp` for "Error type of an own codec" and "Bare ID as the error type"; verify that they fail
- [x] 2.2 Red: add tests for "Comparison with an ID", "Errors of the calls", and "Errors of the application", and change "Error of the callback"; verify that they fail
- [x] 2.3 Green: make `polyglot::error` an alias of `elib::error_code_ext`, give every function the type from the table in `design.md`, use the new IDs in `include/` and in all tests, and remove `err::id` and `err::context`; verify that all tests pass and that a search finds neither of them
- [x] 2.4 Adapt `tests/error_text.hpp` to the new types; verify with a comparison that fails for a trial that the text appears

## 3. An output without room

- [x] 3.1 Red: add tests for "One error through three calls", "Any part without room", "Value wider than its field", and "Text with too little room", and change the expected IDs of the scenarios that the delta specs change; verify that they fail
- [x] 3.2 Green: return `output_buffer_too_small` from the codecs, the fields, and the encoder; verify that all tests pass
- [x] 3.3 Write a frame with every kind of element into every output size below its own; verify that each call returns `codec::output_buffer_too_small` or `field::output_buffer_too_small`
- [x] 3.4 Remove the translation of errors from `value::encode` and `output`, and `encoder::output_buffer_too_small`, as "Errors pass unchanged" says; verify that no function in `include/` compares an error with an ID
- [x] 3.5 Pass the errors of the codec of a `length`, a `checksum`, and a size prefix on; verify that `include/` has no `transform_error`

## 4. Documents

- [x] 4.1 Update the comments, `@retval`, and `docs/groups.dox`; verify that `polyglot_docs` reports nothing, and compare each `@retval` with the function by hand
- [x] 4.2 Update `README.md`: the IDs, "Handle errors" with the modules and contexts, the own codec with an error of the application, and the error of the encoder callback; verify that the examples compile and give the stated results
- [x] 4.3 Update the example comment in `AGENTS.md`; verify that no document outside `openspec/changes/archive/` names an old ID

## 5. Integration

- [x] 5.1 Compare every scenario in `specs/` with the tests; verify that each one has a test or a static assertion
- [x] 5.2 Run the whole Verification Harness of `AGENTS.md` with MSVC and GCC, and build `polyglot_docs`; verify zero warnings, that all tests pass, and that `openspec validate --all --strict --json` reports no failure

## 6. Findings of the independent review

- [x] 6.1 State in the delta of `frame-writing` which error a text in quotes gives that is too wide with its escapes, and that only ASCII numbers and texts report a missing room from `codec`; verify it against `tests/encoder_width.cpp`, `tests/encoder_quoted.cpp`, and `tests/error_calls.cpp`
- [x] 6.2 Correct `README.md`, `NAMING.md`, `docs/groups.dox`, and the comment of `field::invalid_length`; verify that `polyglot_docs` reports nothing

## Workflow follow-up

- Run a fresh read-only review with the `sdd-change-review` skill, and fix its Critical and High findings as new tasks.
- Open a pull request to `main`. After the user's approval, archive the change as the last commit of the branch, and merge with a merge commit.
