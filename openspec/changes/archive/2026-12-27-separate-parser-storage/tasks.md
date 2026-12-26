# Tasks

In every Red task, run the new tests and confirm that they fail for the expected reason before starting the Green task. Scenario names refer to `specs/`. Run the tests in parallel, as `AGENTS.md` says.

The parser refactoring that is still uncommitted in the working tree must be committed first, so that this change and its measurements have a base.

## 1. Codecs without state

- [x] 1.1 Record the sizes from the table in `design.md`, and the code size and speed of a frame with a delimited list, for the code before this change; verify that the numbers are written down for 4.2
- [x] 1.2 Red: add static assertions for each place in "Codec with state" to `tests/schema_constraints.cpp`, where declarations rejected by a `requires` clause are checked: `value`, `length`, `checksum`, and a size prefix, and for a codec without a default constructor; verify that the build fails because the declarations are valid
- [x] 1.3 Green: extend the concept `codec_value` as `design.md` describes; verify that the assertions hold and all tests pass
- [x] 1.4 Add a parser test for "Setting in the type"; it describes behavior that exists already, so verify that it passes now and stays unedited in 2.3

## 2. Results in the storage

- [x] 2.1 Red: add static assertions for "List storage" and "Shared storage" on `detail::storage` to `tests/compile_check.cpp`; verify that the build fails because the type is missing
- [x] 2.2 Red: change `tests/frame_data.cpp` so that it fills a `detail::storage` instead of a `frame`; verify that it does not compile
- [x] 2.3 Green: add `parser/storage.hpp`, let the functions of `parser/` work on `storage<Element>`, keep `m_storage` instead of `m_frame` in `parser`, and make `frame_data` refer to the storage; verify that the new header compiles on its own and that all tests pass, with no parser test edited

## 3. Schema without data

- [x] 3.1 Red: add static assertions for "Empty schema types" to `tests/compile_check.cpp`; verify that the build fails because the types are not empty
- [x] 3.2 Green: remove all members and the constructor of `frame` from the schema, add `codec_type` and `fields_type`, and remove `traits/field.hpp` with its tests, and the `storage_type` aliases of containers with theirs; construct frames as `frame{}` in all tests; verify that the build has zero warnings, that all tests pass, and that the diff of the parser tests changes only how a frame is constructed

## 4. Integration

- [x] 4.1 Change the constructions in `README.md` to `frame{}`, and say where it describes codecs that their settings are template parameters; verify that its examples compile
- [x] 4.2 Compare the sizes, the code size, and the speed with 1.1; verify that the table in `design.md` shows the measured sizes, and report any increase
- [x] 4.3 Run the whole Verification Harness of `AGENTS.md`; verify zero warnings, that all tests pass, and that `openspec validate --all --strict --json` reports no failure

## 5. After the review

- [x] 5.1 Remove the includes that this change left unused in `frame_data.hpp`, `tests/schema_traits.cpp`, and `tests/compile_check.cpp`, and replace the example in `NAMING.md` that shows a removed alias; verify that every header compiles on its own
- [x] 5.2 Call the C++ type of a decoded value `value_type` in `value` and `enumeration`, so that `element_type` always means an element of the schema; remove the aliases that nothing uses or that are used once, and add the rule to `NAMING.md`; verify that the build has zero warnings and that all tests pass without an edit to their expectations
