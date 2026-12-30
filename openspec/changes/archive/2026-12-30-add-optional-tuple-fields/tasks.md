# Tasks

Names in quotes are requirements or scenarios of the delta specs.

- Existing tests and `compile_fail` cases stay as they are. New `compile_fail` cases are registered in `cmake/CompileChecks.cmake` with their diagnostic.
- A Red task is done when its tests fail for the expected reason: a missing name, a wrong result, or a diagnostic that does not appear.
- A Green task is done when its new tests and all earlier ones pass. Run them in parallel, as `AGENTS.md` says.

## 1. The marker and its place

- [x] 1.1 Red: add static assertions to `tests/compile_check.cpp` for "Optional fields at the end"; add `compile_fail` cases for all other scenarios of "Optional fields", those of "Misplaced marker further in" for a list and for a message, and for `content` and `optional` with the diagnostic `constraint`; verify that they fail because `optional` is missing
- [x] 1.2 Green: add `optional`, `concepts::is_optional`, and `traits::required_count`, let `tuple` take the marker, let `has_unique_ids` and `position_id` see it, and add both assertions to `check_children` in `check/structure.hpp`; verify that the cases of 1.1 pass and that the declaration of `tuple` has no new `static_assert`

## 2. The smallest content

- [x] 2.1 Red: add static assertions for "Absent members" and a `compile_fail` case for "Content below the minimum"; also assert the smallest and the largest content of every row of the table in `design.md`; verify that the new assertions fail
- [x] 2.2 Green: calculate the smallest content of a tuple from its required count, and measure the plain elements; verify that the tests of 2.1 pass

## 3. Decoder

- [x] 3.1 Red: add `tests/decoder_optional.cpp` for "Absent fields", "Tuple of optional fields", and "Limits of a tuple with optional fields", and list it in `CMakeLists.txt`; parse every prefix of each valid frame, which must return `frame_not_ready`; cover the contents `5,abc,7`, `5,,7`, `5,abc,`, `5,abc`, `5`, and `5,a,7,9`; verify that it fails
- [x] 3.2 Red: add tests for "Absent fields before reserved fields" to the same file; verify that they fail
- [x] 3.3 Green: let the storage of a tuple hold the plain elements, pass the required count to `parse_members`, and accept empty content if that count is zero; verify that the tests of 3.1 and 3.2 pass
- [x] 3.4 Describe `optional` in `README.md`, in a new section "Optional fields" and in "Read the data", with the difference between an omitted position and an absent field, and name the empty tuple in "Fields before a marker"; verify that the example compiles and gives the printed values

## 4. Encoder

- [x] 4.1 Red: add `tests/encoder_optional.cpp` for "Omitted optional fields" and "Tuple without bytes", and list it in `CMakeLists.txt`; parse every written frame and compare its values and omissions; include an output that is one byte too small; add a `compile_fail` case for "Optional field that is not given"; verify that they fail
- [x] 4.2 Green: rename `detail::is_optional` to `is_omittable`, move the lookup of the argument into one function, count the separators that are owed, and write one separator for a tuple without bytes; verify that the tests of 4.1 pass
- [x] 4.3 Describe in "Give the values" of `README.md` what the encoder writes for omitted optional fields; verify that the example compiles and gives the printed frame

## 5. Integration

- [x] 5.1 Add a decoder and an encoder for a frame with optional fields to `tests/compile_check.cpp`; verify that the build passes
- [x] 5.2 Compare every scenario in `specs/` with the tests; verify that each one has a test, a `compile_fail` case, or a static assertion
- [x] 5.3 Run the whole Verification Harness of `AGENTS.md`, and build `polyglot_docs` if Doxygen is installed; verify zero warnings, that all tests pass, that no expected result of an existing test has changed, and that `openspec validate --all --strict --json` reports no failure

## 6. Findings of the independent review

- [x] 6.1 Red: add tests to `tests/decoder_optional.cpp` for "First optional field that needs no bytes", with an `enumeration` and with an implicit tuple; verify that they fail because the first field is present
- [x] 6.2 Green: clear a tuple of optional fields whose content has no bytes; verify that the tests of 6.1 pass
- [x] 6.3 Add a test to `tests/encoder_optional.cpp` for a tuple without positions as the only position of another tuple, with and without the marker; verify that it passes
- [x] 6.4 Name absent fields in the comments of `field_omitted` and of `get` in `frame_data.hpp`; verify that `polyglot_docs` reports nothing
- [x] 6.5 Run the whole Verification Harness of `AGENTS.md` again

## Workflow follow-up

- Run a fresh read-only review with the `sdd-change-review` skill, and fix its Critical and High findings as new tasks.
- Open a pull request to `main`. After the user's approval, archive the change as the last commit of the branch, and merge with a merge commit.
