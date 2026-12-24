# Tasks

In every Red task, run the new tests and confirm that they fail for the expected reason before starting the Green task. New `compile_fail` cases are added to `cmake/CompileChecks.cmake`.

## 1. Preparation without behavior changes

- [x] 1.1 Let the `content()` overloads take the element through its `Size<Policy>` base, and pass the element in `detail::process()`; verify that the build has zero warnings and all existing tests pass unchanged

## 2. Matched size policy

- [x] 2.1 Red: add static assertions to `tests/schema_constraints.cpp` that `Enum` accepts `size::Matched` and that `Bytes`, `Value`, `Tuple`, and `List` reject it
- [x] 2.2 Red: add tests to `tests/parser_enum.cpp` for "Longest matching case", "Waiting for a case", "No possible case", and the parsing scenarios of "Matched size", with each pair of overlapping cases declared in both orders
- [x] 2.3 Green: add `size::Matched`, `traits::is_size_policy_matched`, the constraint of `Enum`, and the `content()` overload for `Enum`; verify that the tests of 2.1 and 2.2 pass
- [x] 2.4 Add a `compile_fail` case for a `ToRegionEnd` field before a `Matched` field whose cases have the same length; verify that it fails with the message about a fixed wire suffix

## 3. Empty case

- [x] 3.1 Red: add tests for an unlisted key that is delivered through the empty case and for a listed case that is still possible; add `compile_fail` cases for a frame with only such an `Enum`, and for such an `Enum` beside `Contents` with a message without fields
- [x] 3.2 Green: replace the check of the member count in `check_message()` with the smallest wire size of the frame and the message, and apply it to frames without `Contents`; verify that the tests of 3.1 and the existing `contents_empty_frame` case pass
- [x] 3.3 Add a test for a list of `Matched` elements with an empty case that receives unlisted bytes; verify that parsing ends with an error

## 4. Cases that can never match

- [x] 4.1 Red: add `compile_fail` cases for a case that contains the terminator of its container (under `size::Matched` and `size::Fixed`), the separator of its container, and a scanned `Stop` (under `size::ToRegionEnd`); add static assertions for a case before the scan starts and for a `Stop` at a known position, and a test for a separator inside an enclosure
- [x] 4.2 Green: compare every `Enum` case with the surrounding scans in `check_element()`; verify that the tests of 4.1 and all existing schemas pass

## 5. Message selection

- [x] 5.1 Add a test to `tests/parser_contents.cpp` with the frame of `design.md`: a reply without fields, a reply with data, an unlisted reply, every split of each frame, and two frames in one input
- [x] 5.2 Verify that the tests of groups 2 to 5 fail when the rule they protect is broken in a temporary copy of the library: the longest case, the wait for a longer case, the end of the region, the empty case, and each surrounding sequence

## 6. Documentation and integration

- [x] 6.1 Add `size::Matched` to the size policies in `README.md`, and use it in the text about keys of text protocols; verify that all examples compile and run as written
- [x] 6.2 Compare every scenario in `specs/` with the tests and verify that each one has a test or a static assertion
- [x] 6.3 Run the full verification harness from `AGENTS.md`: a build with zero warnings, all tests including `compile_fail`, and the strict spec gate

## 7. Findings of the independent review

- [x] 7.1 State in the spec and in `design.md` that the check for an empty frame ignores the match policy, and that a sequence across the end of a case is not checked
- [x] 7.2 State in `README.md` that a line which only starts with a listed key is an error
- [x] 7.3 Add a frame with a `size::Matched` key and `Contents` to `tests/compile_check.cpp`
- [x] 7.4 Run the full verification harness from `AGENTS.md`

## Workflow follow-up

- Run a fresh read-only review with the `sdd-change-review` skill, and fix its Critical and High findings as new tasks.
- Open a pull request to `main`. After approval, archive the change as the last commit of the branch, before the merge, and merge with a merge commit.
