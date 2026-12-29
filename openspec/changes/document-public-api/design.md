# Design

## Context

See `proposal.md` for the motivation. Without comments are about 40 public types and 150 of their members. Of all types and functions, public or not and with overloads counted once, about 200 have no comment, and about 130 have a plain one. Doxygen 1.17 reads the templates and `requires` clauses of the headers.

## Goals / Non-Goals

**Goals:**

- An editor shows everything that a caller needs when the pointer rests on a name.
- A build finds a `@param` that no longer fits its function.

**Non-Goals:**

- A complete reference of the behavior. `AGENTS.md` keeps it in `openspec/specs/`.
- Comments for everything that Doxygen can see.

## Decisions

### Style

```cpp
/**
 * Parses one frame from the first byte of the data, and calls the callback once if the frame is valid.
 *
 * @param data  The received bytes. The callback gets spans into them.
 *
 * @return The number of bytes of the frame. The next frame starts behind them.
 * @retval err::id::frame_not_ready  The frame is incomplete. Call again with the same bytes and the new ones behind them.
 * @retval err::id                   Any other error: the frame is invalid, and the callback has not run.
 */
```

- A longer comment starts with `/**`. Doxygen ignores `/*`.
- An empty line stands between the description, `@tparam`, `@param`, and `@return`. Lines of the same kind follow one another, and so do `@return` and `@retval`.
- The first sentence is the short description, so `@brief` is not used. The option `JAVADOC_AUTOBRIEF` makes this work.
- A short comment stands in one line: `//! More bytes are needed.` before a type or a function, and `//!< More bytes are needed.` behind an enumerator or a data member.
- `//` stays inside functions, behind private data members, and for the titles of sections. A declaration has only one comment: it replaces the `//` in front of it.
- Examples have one line. Longer ones stay in `README.md`.

### What gets a comment

| Group | Contents | Detail |
| :-- | :-- | :-- |
| Calls | `parser`, `writer`, `frame_builder`, `list_builder`, `set`, `frame_data`, `err::id` | parameters, results, errors, lifetime |
| Schema | `frame`, framing fields, elements, cases, containers, contents, `size`, `split`, `match` | purpose, template parameters, one example |
| Codecs | `codec::ascii`, `codec::bin`, and the contract of a custom codec | purpose, template parameters |
| Library | `detail`, `traits`, `check` | a short comment; more lines only where the old one had them |

A namespace gets one short comment in one header, because Doxygen shows functions and enumerations only in a namespace that has one. `polyglot::codec` has no header of its own, so its comment stands in `docs/groups.dox`. `polyglot::concepts` has none, because Doxygen would list it in every group whose region contains such a concept.

`EXCLUDE_SYMBOLS` keeps the last group out of the pages: its comments are for editors. Every public function has a comment, also a simple one such as `size()`. Type aliases, constants, data members, and deleted functions need none, and `HIDE_UNDOC_MEMBERS` hides those without one. Every overload and specialization has a comment of its own, so that no declaration stands bare next to one with a comment.

### Groups and overviews

`docs/groups.dox` defines the tree of the pages: Calls; Schema with framing fields, elements, containers, messages, size policies, and split policies; Codecs. A header puts its public names into a group with one region:

```cpp
namespace polyglot
{
  //! @addtogroup calls
  //! @{
  ...
  //! @}
}
```

A region was preferred to `@ingroup` in every comment, because an editor would show that line with each name. Concepts that only check template arguments are in no group. Those of a codec are, because an application may write one. The functions of `polyglot::version` are in none either.

Only `parser/reader.hpp`, `parser/container.hpp`, `writer/output.hpp`, and `schema/check/structure.hpp` have an overview with `@file`: their functions work together in a way that no single comment shows. In the other headers it would repeat the file name. The pages show the overviews in the list of files, although the names inside are left out.

### The target

`doxygen_add_docs` of CMake creates `polyglot_docs`, so the repository needs no Doxyfile. It exists only if polyglot is the top-level project and Doxygen is installed, and it is not a part of `all`. `WARN_AS_ERROR` makes it fail on a `@param` that names no parameter, and on a function that describes only some of its parameters.

A trial on a copy of the headers reported a renamed parameter, and one wrong warning: Doxygen misreads the inline code `"say \"hi\"",42\n` in `README.md`. It moves into a code block.

Alternative that was rejected: a warning for every public name without a comment. It would demand comments for members that only the library uses.

## Risks / Trade-offs

- **Comments can restate the specs and then contradict them** → a comment says only what a call needs.
- **Links from `README.md` to folders of the repository do not work in the HTML pages** → accepted, because the pages are not published.
- **Doxygen finds neither a wrong name behind `@tparam` or `@retval` nor a missing `@tparam` or `@return`, and accepts a function without any `@param`** → the review compares them with the declarations.
- **A public name without a comment is not reported** → each group of tasks lists its headers.
