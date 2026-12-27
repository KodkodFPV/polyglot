# Tasks

This change is a refactoring without new behavior, so it has no Red tasks: the existing tests are its safety net. Do not edit any test except `tests/schema_traits.cpp`. Run the tests in parallel, as `AGENTS.md` says. Start after the change `empty-first-member` is merged.

## 1. The end of a field

- [x] 1.1 Add `schema/traits/suffix_width.hpp` with `fixed_width`, `is_open_ended`, `position_marker`, `is_covered`, `suffix_width`, and `member_suffix_width`, as `design.md` describes, and add assertions for them to `tests/schema_traits.cpp` that cover every frame with a `field_boundary` assertion; verify that the old and the new assertions hold together
- [x] 1.2 Use the new traits in `make_reader` and in `parser/container.hpp`; verify that all parser tests pass
- [x] 1.3 Use them in `schema/check/structure.hpp`, and remove `schema/traits/boundary.hpp`, `reserved_width`, `independent_end`, and the old assertions; verify that all `compile_fail` tests pass with their diagnostics

## 2. Possible sizes

- [x] 2.1 Replace `wire_size::exact` with `fixed_width` and `fixed_size`; verify that `tests/schema_structure.cpp` compiles and that all `compile_fail` tests pass
- [x] 2.2 Move the rest of `schema/traits/wire_size.hpp` to `schema/check/wire_size.hpp` in the namespace `polyglot::check`; verify that the new header compiles on its own and that nothing in `parser.hpp`, `parser/`, or `schema/traits/` includes it directly

## 3. Integration

- [x] 3.1 Run the whole Verification Harness of `AGENTS.md`; verify zero warnings, that all tests pass, that only `tests/schema_traits.cpp` differs among the tests, and that `openspec validate --all --strict --json` reports no failure

## 4. After the review

- [x] 4.1 Correct the reasoning about the second attempt in `design.md`, and name the exceptions in `design.md` and `proposal.md`; verify that `openspec validate --all --strict --json` reports no failure
