# Design

## Context

See `proposal.md` for the motivation. The image `ubuntu-26.04` has GCC 15.2, and `windows-2025-vs2026` has Visual Studio 2026. The author uses the same compilers.

## Goals / Non-Goals

**Goals:**

- A pull request shows whether both compilers accept it and all tests pass.
- A read outside the received bytes is found, even if the result of a test is right.

**Non-Goals:**

- A matrix of versions. Which older compilers polyglot supports is not decided.

## Decisions

- **The images have a fixed name instead of `ubuntu-latest`.** A new image with another compiler then arrives by a change of this file, not on its own.
- **`CMAKE_COMPILE_WARNING_AS_ERROR` is set only in the workflow.** `CMakeLists.txt` keeps warnings as warnings, because another compiler of a user must not stop a local build.
- **The sanitizers are a part of the only build with GCC.** A build of its own for them would double the time and run the same tests.
- **The commands are those of `AGENTS.md`**, with options. The files run them directly, so there is no script to keep in step.
- **A new push cancels the run of the same branch**, because its result is not needed any more.

A run takes a few minutes for each compiler. Both run at the same time.

## Risks / Trade-offs

- **An update of an image can bring a compiler with new warnings** → the run fails without a change of the library. The warning must then be fixed or turned off.
- **The configuration downloads Catch2** → a run fails if GitHub cannot be reached. It can be started again.
