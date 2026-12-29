# Tasks

Every task changes comments only, except where it names another file. A group is done when `polyglot_docs` succeeds, the build has no warnings, and `git diff` shows no changed line of code.

## 1. Target and style

- [x] 1.1 Add the target `polyglot_docs` to `CMakeLists.txt`; verify that it builds the pages, that the build works without Doxygen, and that `all` does not build it
- [x] 1.2 Move the line of `README.md` that Doxygen misreads into a code block; verify that the target reports no warning
- [x] 1.3 State the style in `AGENTS.md`; verify that it agrees with `design.md`

## 2. Calls

- [x] 2.1 Comment `parser.hpp`, `writer.hpp`, `writer/list.hpp`, `writer/given.hpp`, `frame_data.hpp`, and `error.hpp`; verify each statement against the specs `frame-parsing`, `frame-writing`, `frame-filling`, and `frame-data-access`
- [x] 2.2 Show this group to the user before the next one; verify that the user agrees with the style

## 3. Schema

- [x] 3.1 Comment `schema/frame.hpp` and `schema/fields/`; verify against `schema-model`, `framing-fields`, `enum-matching`, and `content-selection`
- [x] 3.2 Comment `schema/policy/`; verify against `field-boundaries`, `container-splitting`, and `enclosures`, and run each example of a size policy once with the parser

## 4. Codecs

- [x] 4.1 Comment the headers in `codec/` and the contract of a codec in `schema/concepts.hpp`; verify against `value-codecs`

## 5. Library

- [x] 5.1 Give the declarations in `schema/traits/`, `schema/check/`, `parser/`, `writer/`, and every `detail` a short comment, and turn the present `//` in front of a declaration into `//!`; verify that a script finds no declaration without a comment, including every overload and specialization
- [x] 5.2 Comment the functions of `polyglot::version` in `cmake/version.hpp.in`; verify that the generated header has the comments

## 6. Groups and overviews

- [x] 6.1 Define the groups in `docs/groups.dox`, and put the public names into them; verify that the pages show every public name in exactly one group, except the concepts for template arguments, the helpers of the library, and `polyglot::version`
- [x] 6.2 Write the overviews of the four headers in `design.md`; verify each statement against the code

## 7. Integration

- [x] 7.1 Name the target in `README.md`; verify that the commands work as written in a fresh copy
- [x] 7.2 Build with zero warnings, and run `openspec validate --all --strict --json`; verify that a wrong name behind `@param` makes `polyglot_docs` fail, that a program with the examples of the comments gives the stated results, and that every header is the same as before without its comments, so that no test run is needed

## Workflow follow-up

- Fresh read-only review with the `sdd-change-review` skill, then the pull request, and the archive after its approval.
