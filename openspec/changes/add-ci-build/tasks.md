# Tasks

## 1. Library

- [x] 1.1 Make the sign extension in `codec/binary_integer_le.hpp` and `codec/binary_integer_be.hpp` an explicit conversion; verify that a build with `-fsanitize=undefined` and warnings as errors succeeds, and that all tests pass with GCC and MSVC
- [ ] 1.2 Replace the inner lambda of `check_frame_elements` in `schema/check/structure.hpp` with a function; verify that MSVC 19.52 on GitHub accepts it, and that all tests pass with GCC and MSVC

## 2. Workflow

- [ ] 2.1 Add `.github/workflows/build.yml` with the jobs `gcc` and `msvc`; verify on the pull request that both build without warnings and run all tests, as many as a local run

## Workflow follow-up

- After the merge, the owner of the repository can make both jobs required for `main`.
