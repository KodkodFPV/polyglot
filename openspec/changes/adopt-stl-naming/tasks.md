# Tasks

No behavior changes, so there are no Red-Green pairs: the existing tests are the safety net. "Verify the group" means a build with zero warnings and all tests passing, including `compile_fail`, with the same number of tests as in 1.1. All new names are in `design.md`.

## 1. Guideline

- [x] 1.1 Build the unchanged library, run all tests, and record the number of passing tests in this file: 273, of which 130 are `compile_fail`
- [x] 1.2 Add `NAMING.md` with the rules from `design.md`; verify that every example in it is a name from the design or the library
- [x] 1.3 Require `NAMING.md` for all code in `AGENTS.md`; verify that the rule links to the file and does not repeat its contents

## 2. Functions and the boundary variable

- [x] 2.1 Rename the functions that give up the noun, and `traits::boundary<>` to `traits::field_boundary<>`, in the library and tests; verify the group

## 3. Errors and codecs

- [x] 3.1 Rename `err::ID` and its enumerators in the library, tests, and `README.md`; verify the group
- [x] 3.2 Rename the codecs, their `Prefix` and `LetterCase` enumerations, their aliases, and their diagnostics, in the library, tests, `cmake/CompileChecks.cmake`, and `README.md`; verify the group

## 4. Schema

- [x] 4.1 Rename the size, split, and match policies with their aliases and diagnostics, including `Size` to `size_policy` and the member of `split::sequence` to `value`; verify the group
- [x] 4.2 Rename the elements, enum cases, containers, contents, framing fields, `Frame`, and `FrameData` with their aliases and diagnostics; verify the group
- [x] 4.3 Rename the concepts, the types in `traits` and `check`, and the template parameter `ID` to `Id`; verify the group

## 5. Parser, tests, and examples

- [x] 5.1 Rename `Parser`, its aliases and constants, the types in `parser/`, and the `boundary` template parameters; verify the group
- [x] 5.2 Rename the types, aliases, and enumerators that the tests declare, and write the `POLYGLOT_CASE_` macros in upper case; verify the group
- [x] 5.3 Rename the remaining names in the examples, tables, and text of `README.md`, and in `AGENTS.md`; verify that every example compiles and runs as written

## 6. Integration

- [x] 6.1 Search `include/`, `tests/`, `cmake/`, `README.md`, and `AGENTS.md` for old names and for `PascalCase` outside template parameters; verify that only intended matches remain
- [x] 6.2 Compare the tests before and after the change with all names normalized; verify that no input, expected value, or assertion differs
- [x] 6.3 Replace the old names in the `Purpose` of `container-splitting`, `content-selection`, and `enum-matching` in `openspec/specs/`; verify that no other text in these files changes
- [x] 6.4 Compile a program that includes every public header with GCC in C++23 mode; verify that it has no errors
- [x] 6.5 Run the full verification harness from `AGENTS.md`: a build with zero warnings, all tests including `compile_fail`, and the strict spec gate

## 7. Review findings

- [x] 7.1 Rename the internal functions that the last table under "Functions that give up the noun" in `design.md` lists; verify that no old name remains
- [x] 7.2 Begin the two callback diagnostics with `parser:`, in the library and in `cmake/CompileChecks.cmake`; verify that both `compile_fail` cases pass
- [x] 7.3 Rename the parameter `text` of `codec::ascii::text::encode()` to `value`; verify that GCC reports no hidden member in this header under `-Wshadow`
- [x] 7.4 Correct the reason for the rule on `<` in `NAMING.md` and `design.md`, and align the comments in `parser/region.hpp`
- [x] 7.5 Repeat the checks of 6.4 and 6.5

## Workflow follow-up

- Run a fresh read-only review with the `sdd-change-review` skill, and fix its Critical and High findings as new tasks.
- Open a pull request to `main`. After approval, archive the change as the last commit of the branch, before the merge, and merge with a merge commit.
- After archiving, verify that `openspec/specs/` contains none of the old names, except the scenario title "Later Length".
