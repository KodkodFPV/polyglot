# Tasks

## 1. Warning levels of the tests

- [x] 1.1 Set `/W4 /wd4459` for MSVC and `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion` for other compilers on `polyglot_tests` and `polyglot_header_checks`; verify that the builds now report the warnings of `design.md`

## 2. Headers

- [x] 2.1 Remove C4189 in `is_covered`, and C4702 with an own overload of `parse_content` for closed lists; verify that the MSVC builds in Debug and Release report neither
- [x] 2.2 Make the five conversions explicit, and those in `tests/schema_conversion.cpp` and `tests/frame_data.cpp`; verify that the GCC and MSVC builds report no warning

## 3. Other projects

- [x] 3.1 Add the include directory as `SYSTEM` if polyglot is not the top-level project; verify with a project that adds polyglot as a subdirectory and compiles the examples of `README.md` with `/W4`, and with the GCC options

## 4. Integration

- [x] 4.1 Build everything with MSVC and GCC without warnings, and run all tests with both; run `openspec validate --all --strict --json`

## Workflow follow-up

- The user decided to skip the independent review, because only a few lines of the library change. Next are the pull request and the archive.
