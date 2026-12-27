# Tasks

In every Red task, run the new tests and confirm that they fail for the expected reason before starting the Green task. Scenario names refer to `specs/`. Run the tests in parallel, as `AGENTS.md` says.

## 1. Members behind an empty case

- [x] 1.1 Red: add the schemas of "Conflicting marker behind an empty case" and "Conflicting case behind an empty case" to `tests/compile_fail/schema_recursive.cpp`, and register them in `cmake/CompileChecks.cmake` with the existing diagnostics for markers and cases; verify that both tests fail because the schemas compile
- [x] 1.2 Red: add "Enclosure behind an empty case" with both inputs to `tests/parser_enum.cpp`; verify that it fails because elements are missing
- [x] 1.3 Add both schemas of "No empty case" to `tests/schema_structure.cpp` as static assertions; they are valid today, so verify that they compile now and stay unedited in 1.4
- [x] 1.4 Green: replace `first_member` with `first_members`, and use the list in `openings` and `cases_start_with`, as `design.md` describes; remove the assertion for `openings<void>` from `tests/schema_traits.cpp`, because no element is `void` any more, and add one for the `openings` of a tuple that starts with an empty case; verify that the tests of 1.1 to 1.3 pass and that no other test needed an edit

## 2. Integration

- [x] 2.1 Run the whole Verification Harness of `AGENTS.md`; verify zero warnings, that all tests pass, and that `openspec validate --all --strict --json` reports no failure

## 3. After the review

- [x] 3.1 Add an assertion to `tests/schema_traits.cpp` for a tuple that starts with two enumerations with an empty case; verify that it holds, and that it fails if `find_first_members` looks only one member further
- [x] 3.2 Extend "Opening marker" in `enclosures` with the member behind an empty case, and state all known limits in `design.md` and `proposal.md`; verify that `openspec validate --all --strict --json` reports no failure
