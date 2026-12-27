# Tasks

The parser is refactored without new behavior, and the existing tests are its safety net: do not edit any of them. Tests for the new functions of the fields go to `tests/schema_conversion.cpp`. Run the tests in parallel, as `AGENTS.md` says.

## 1. Fields convert their values

- [x] 1.1 Record the code size of one frame with a `length`, a list, a tuple with a quotable text, and a `checksum`, built with GCC at `-O2` and `-Os`, for the comparison in 3.2; verify that both numbers and the used frame are noted in `design.md`
- [x] 1.2 Red: add `tests/schema_conversion.cpp` with a test for every scenario of the delta spec, and list it in `CMakeLists.txt`; verify that the build fails because `decode` and `encode` are missing
- [x] 1.3 Green: add both functions to `schema/fields/elements.hpp` and `schema/fields/framing.hpp`; verify that the new tests pass
- [x] 1.4 Call `Element::decode` in `parse_content` for fields without members, and move that function to `parser/container.hpp`; move `clear` and `set_quote` to `parser/storage.hpp`; remove `parser/element.hpp` and `parser/framing.hpp`; verify that all tests pass and that nothing includes the removed headers

## 2. The reader

- [x] 2.1 Replace the call of `stands()` to itself with the loop from `design.md`; verify that all tests pass
- [x] 2.2 Move the class `cursor` to `parser/cursor.hpp` and derive `reader` from it; verify that all tests pass
- [x] 2.3 Move `escaped_width`, `take_enclosure`, and `copy_text` to `parser/quote.hpp` as free functions; verify that all tests pass, that `cursor.hpp` and `reader.hpp` include nothing from `schema/`, and that `frame_data.hpp` does not include `reader.hpp`

## 3. Integration

- [x] 3.1 Run the whole Verification Harness of `AGENTS.md`; verify zero warnings, that all tests pass, that no existing test file differs, and that `openspec validate --all --strict --json` reports no failure
- [x] 3.2 Compare the code size with that of 1.1; verify that both results are in `design.md`, and tell the user about any growth

## 4. Fixed fields fill themselves

- [x] 4.1 Red: extend `tests/schema_conversion.cpp` with the scenarios for fixed sizes of the requirements "Output of a field" and "Failed field conversion"; verify that they fail
- [x] 4.2 Green: add `write_field` to `schema/fields/elements.hpp` and use it in `encode` of `value`, `enumeration`, `length`, and `checksum`; verify that the new tests pass
- [x] 4.3 Run the whole Verification Harness of `AGENTS.md` again; verify zero warnings, that all tests pass, that no existing test file differs, and that `openspec validate --all --strict --json` reports no failure

## 5. The prefix of `size::dynamic`

- [x] 5.1 Red: add tests for the scenarios of the requirement "Conversion of a size prefix" to `tests/schema_conversion.cpp`; verify that the build fails because the functions are missing
- [x] 5.2 Green: add `decode` and `encode` to `size::dynamic`, share the writing of a size with `length`, and call `decode` in `parser/size.hpp`; verify that the new tests pass and that nothing in `parser/` or `parser.hpp` calls a codec
- [x] 5.3 Run the whole Verification Harness of `AGENTS.md` again, and compare the code size with that of 1.1; verify zero warnings, that all tests pass, that no existing test file differs, and that `openspec validate --all --strict --json` reports no failure

## 6. After the review

- [x] 6.1 Red: add tests for the scenarios "Binary value of an open size", "Binary value with too little room", and "Neither room nor a possible value" to `tests/schema_conversion.cpp`; verify that they fail
- [x] 6.2 Green: let `encode` of a `value` take the `encoded_size` of its codec where the size is open, and test the room first in `encode_size`; verify that the new tests pass
- [x] 6.3 State in the delta spec and in `schema/fields/elements.hpp` that `decode` under `size::fixed<N>` expects exactly `N` bytes; verify that both name it
- [x] 6.4 Run the whole Verification Harness of `AGENTS.md` again; verify zero warnings, that all tests pass, that no existing test file differs, and that `openspec validate --all --strict --json` reports no failure
