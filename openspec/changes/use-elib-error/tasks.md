# Tasks

Names in quotes are requirements or scenarios of the delta specs.

- Existing tests get only new type names. No expected result changes.
- A Red task is done when its tests fail for the expected reason: a missing name, a wrong type, or a wrong result.
- A Green task is done when its new tests and all earlier ones pass. Run them in parallel, as `AGENTS.md` says.

## 1. Dependency

- [x] 1.1 Raise `cmake_minimum_required` to 3.25, add elib to `CMakeLists.txt` as in `design.md`, and link it to `polyglot`; verify that a new build tree configures and builds
- [x] 1.2 Add the include directory of elib to the command in `cmake/CompileChecks.cmake`; verify that all `compile_fail` tests pass
- [x] 1.3 Replace the rule about external libraries under "Architecture" in `AGENTS.md`, and keep the sentence behind it; verify that nothing else in this section changed
- [x] 1.4 Name elib, its smallest version 2.9.0, CMake 3.25, and the use of an existing `elib` target in "Add it to a project" of `README.md`; verify it against `CMakeLists.txt`

## 2. The IDs

- [x] 2.1 Red: add `tests/error.cpp` for "Every ID is a failure", "Every ID has a text", and "Every ID as a common code", over all numbers from 1 to `content_unknown`, and list it in `CMakeLists.txt`; verify that it fails
- [x] 2.2 Green: start `err::id` at 1, and add `err::context` and the specialization of `elib::error_traits` to `error.hpp`; verify that the tests of 2.1 pass, and that GCC warns if one `case` is removed for a trial

## 3. The error type

- [x] 3.1 Red: change the static assertions for `process()` and the codecs in `tests/compile_check.cpp`, and add those for `fill` and for `get` of a text in a frame, a tuple, and a list ("Result types"); verify that they fail
- [x] 3.2 Red: add a codec with the bare ID in `decode`, and one with it in `encode`, to `tests/schema_constraints.cpp` for "Bare ID as the error type"; verify that the assertions fail because the codecs are accepted
- [x] 3.3 Red: add tests for "Comparison with an ID" and "Errors of the calls" to `tests/error.cpp`; verify that they fail
- [x] 3.4 Green: use `elib::error<err::id>` for every error in `include/`, with an explicit return type for the lambdas of `transform_error`, and in the types of the tests and of `tests/compile_fail/`; verify that all tests pass, and that a search finds no `err::id` as an error type, a parameter for an error, or a stored error
- [x] 3.5 Add a `Catch::StringMaker` for the error to a test header, and include it in every test file that compares `error()` itself; verify with a comparison that fails for a trial that the text appears
- [x] 3.6 Update the comments of the calls and of `concepts::codec_value`, and `docs/groups.dox`; verify that `polyglot_docs` reports nothing
- [x] 3.7 Update the result types in `README.md`, and add an example with `error().message()` and a section about an own codec; verify that the examples compile and give the stated results
- [x] 3.8 Use the new type in the style example of `AGENTS.md`; verify that no document outside `openspec/changes/archive/` names the old result type

- [x] 3.9 Add the alias `polyglot::error` with a static assertion that it is `elib::error<err::id>`, use it in the headers, tests, `README.md`, and `AGENTS.md`, and rename the local variables that would hide it to `result`; verify that all tests pass and that a search finds the full name only at the alias, at the assertion, and where `README.md` explains it

## 4. Integration

- [x] 4.1 Build a small application outside the repository that adds polyglot with `add_subdirectory`, once with its own `elib` target and once without, and passes an error of `process()` on as an `elib::error_code_ext`; verify with MSVC and GCC that it runs and prints the number, the context, and the text
- [x] 4.2 Compare every scenario in `specs/` with the tests; verify that each one has a test or a static assertion
- [x] 4.3 Run the whole Verification Harness of `AGENTS.md` with MSVC and GCC, and build `polyglot_docs`; verify zero warnings, that all tests pass, that no expected result of an existing test has changed, and that `openspec validate --all --strict --json` reports no failure

## 5. Findings of the independent review

- [x] 5.1 Look for the target `elib::elib` instead of `elib`, link it, and fetch the tag `v2.10.0`; name both in `README.md`; verify that an application configures, builds, and runs without elib, with elib from `add_subdirectory`, and with elib from `find_package`
- [x] 5.2 Run the whole Verification Harness of `AGENTS.md` again with MSVC and GCC

## Workflow follow-up

- Run a fresh read-only review with the `sdd-change-review` skill, and fix its Critical and High findings as new tasks.
- Open a pull request to `main`. After the user's approval, archive the change as the last commit of the branch, and merge with a merge commit.
