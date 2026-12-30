# Tasks

No scenario changes its behavior, so there are no new tests. The existing ones cover the renamed classes.

## 1. Rename

- [x] 1.1 Rename the classes, headers, and internal folders, and use the new names in tests, diagnostics, and documents; verify that the reverse replacement gives the files of `main` again
- [x] 1.2 Verify that no `parser` or `writer` is left outside `openspec/` and `.agents/`

## 2. Integration

- [x] 2.1 Build with MSVC without warnings, run all tests, and build `polyglot_docs`
- [x] 2.2 Run `openspec validate --all --strict --json`

## Workflow follow-up

- Open a pull request to `main`. The checks there also build and test with GCC.
- Archive the change as the last commit. In the same commit, use the new names in the purposes of `content-selection`, `frame-filling`, `frame-parsing`, and `frame-writing`, and in the scenario names "Data refers to parser storage", "Schema that the parser rejects", and "Unsuitable writer callback".
- Merge with a merge commit.
