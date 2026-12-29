# Design

## Context

See `proposal.md` for the motivation. All tests were compiled once with `/W4` (Debug and Release) and once with the GCC options:

| Warning | Place | Cause |
| :-- | :-- | :-- |
| C4189, unused variable | `is_covered` in `schema/traits/suffix_width.hpp` | MSVC sees no use of `length` if the condition is false |
| C4702, unreachable code | `parse_content` of a list in `parser/container.hpp`, only without optimization | a branch of `if constexpr` returns, and the code behind it stays |
| C4459, a local name hides a global one | eight places with the examples of `README.md` | names of the application |
| `-Wconversion`, `-Wsign-conversion` | five lines in `codec/` and `schema/fields/elements.hpp` | implicit conversions of small integers and of distances |
| C4244 and `-Wsign-conversion` | `tests/frame_data.cpp`, `tests/schema_conversion.cpp` | the tests assign an `int` to a smaller or an unsigned type |

None of them is a defect of the behavior.

## Goals / Non-Goals

**Goals:**

- An application sees no warning that it cannot change.
- A new warning in a header shows up when the tests are built.

**Non-Goals:**

- No warnings at levels that report style, such as `/Wall`.

## Decisions

- **`is_covered` tests `position_length<Frame> < Index` without a variable.** `npos` is the largest value, so it needs no test of its own.
- **A closed list without a size of its own gets an overload of `parse_content`.** Its constraint replaces the branch. The two functions share only one line. An `else` around the rest of the old function would also work, but keeps two different jobs in one function.
- **System headers only for other projects.** `target_include_directories` gets `SYSTEM` if polyglot is not the top-level project. For its own tests the headers stay ordinary, because their warnings must be seen. `SYSTEM` alone is not enough: MSVC reports C4702 also for system headers. Renaming the variables does not help against C4459, because an application can use any name.
- **The levels are options of the tests and of `polyglot_header_checks`, not of the target `polyglot`.** An application chooses its own. C4459 is off there: the tests declare global names as well.
- **Warnings are no errors.** Another version of a compiler could then stop the build of the tests for a reason that is no defect.

There is no effect on memory, on timing, or on the code of an application.

## Risks / Trade-offs

- **System headers also hide a useful warning about a header, such as a deprecated function** → the tests of polyglot still show it.
- **The new overload must take exactly the lists of the old branch** → the constraint is the old condition, and the tests cover both kinds of lists.
