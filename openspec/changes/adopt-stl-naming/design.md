# Design

## Context

See `proposal.md` for the motivation. The rules come from the naming guide of the `elib` library, which follows the C++ standard library. This document records the complete result, so that `elib` is not needed to understand it.

The code already follows the guide in its namespaces, file names, functions, variables, and public data members. The rest cannot be changed by replacing letters alone: some new names are keywords, and others are already taken by a namespace, a function, or a member.

## Goals / Non-Goals

**Goals:**

- One written set of rules that covers every identifier in the repository.
- Every intermediate step compiles and passes the tests.

**Non-Goals:**

- Aliases for the old names. No known code uses them.
- Better names for identifiers that already follow the rules.

## Decisions

### The rules in `NAMING.md`

| Entity | Style | Example |
| :--- | :--- | :--- |
| Namespace, file | `snake_case` | `polyglot::split`, `frame_data.hpp` |
| Class, struct, enumeration | `snake_case` | `frame_data`, `err::id` |
| Enumerator, constant | `snake_case` | `frame_not_ready`, `field_count` |
| Concept | `snake_case` | `concepts::codec_value` |
| Type alias | `snake_case`, with `_type` when the plain noun is taken | `value_type`, `storage_type`, `byte_view` |
| Function, variable, parameter | `snake_case` | `find_enclosure()`, `consumed` |
| Private data member | `m_` and `snake_case` | `m_frame` |
| Public data member | `snake_case` | `value`, `count` |
| Template parameter of any kind | `PascalCase` | `Codec`, `MinNum`, `Id` |
| Macro | `UPPER_CASE` | `POLYGLOT_CASE_EMPTY_FRAME` |

- A type, a variable, or a member is a noun. A function that does work starts with a verb: `find_enclosure()`, `get_field()`. A simple property stays a noun, as in the standard library: `size()`, `max_value()`. A check reads as a statement: `is_valid()`, `accepts_size()`.
- If a type and a function would share a name, the type keeps the noun and the function gets a verb.
- An interface has no `I` prefix.

### Two rules differ from the guide

**Private members keep `m_`** instead of a trailing underscore. The project already uses the prefix everywhere.

**All template parameters are `PascalCase`.** The guide asks for `snake_case` in non-type parameters, although its own example is `size_t N`. With `snake_case`, a parameter could not be published under its own name:

```cpp
template<std::size_t From, std::size_t To, std::size_t N, concepts::codec_length Codec>
struct length : size_policy<size::fixed<N>>
{
  static constexpr std::size_t from = From; // Does not compile if the parameter is also named `from`.
  static constexpr std::size_t to = To;
};
```

The standard library does the same: `std::span` has the parameter `Extent` and the member `extent`. For the same reason the parameter `ID` becomes `Id`, and `traits::Boundary boundary` in `parser.hpp` becomes `traits::boundary Boundary`.

### Names that need more than a new case

| Now | Problem | New |
| :--- | :--- | :--- |
| `Enum` | `enum` is a keyword | `enumeration` |
| `codec::ascii::Float` | `float` is a keyword | `codec::ascii::floating_point`, after `std::floating_point` |
| `Size` | `polyglot::size` is a namespace | `size_policy` |
| `split::Sequence::sequence` | A static member must not have the name of its class | The type becomes `split::sequence`, its member `value` |

`size_policy` and the concept `concepts::size_policy` are in different namespaces and do not conflict.

`struct value` keeps its data member `value`. C++ allows this for a non-static member of a class without a user-declared constructor. GCC 15.2 and MSVC 19.51 accept it.

### Functions that give up the noun

| Now | New |
| :--- | :--- |
| `detail::enclosure()` | `find_enclosure()` |
| `detail::content()` | `find_extent()` |
| `traits::detail::boundary()` | `find_boundary()` |
| `Parser::region()` | `find_region()` |
| `traits::wire_size()` | `measure_element()` |
| `traits::wire_sizes()` | `measure_fields()` |
| `traits::field()` | `get_field()` |
| `traits::field_start()`, `field_stop()`, `field_delimiter()`, `field_length()`, `field_checksum()` | `get_start()`, `get_stop()`, `get_delimiter()`, `get_length()`, `get_checksum()` |

The variable template `traits::boundary<Index, Frame>` becomes `field_boundary<Index, Frame>`, beside the existing `message_boundary`.

`find_region()`, `measure_fields()`, and the last row collide with nothing. They change so that functions of one family are named alike.

These internal functions also collide with nothing, but their names did not follow the rules on verbs and checks:

| Now | New |
| :--- | :--- |
| `traits::position()` | `find_position()` |
| `covering_length_end()` | `find_length_end()` |
| `frame_scans()`, `message_scans()` | `collect_frame_scans()`, `collect_message_scans()` |
| `same_id()`, `same_field_id()`, `same_field()`, `same_condition()` | `is_same_id()`, `is_same_field_id()`, `is_same_field()`, `is_same_condition()` |
| `unique_ids()`, `unique_values()`, `unique_sequences()`, `unique_fields()`, `unique_markers()` | `has_unique_ids()`, `has_unique_values()`, `has_unique_sequences()`, `has_unique_fields()`, `has_unique_markers()` |

### Order of the work

Functions are renamed before types, because a type can take its noun only when the function has released it. Each group renames the library, the tests, the diagnostics, and `README.md` together, so that the build stays green after every group.

### Living specs

The delta renames names inside 97 requirements and changes nothing else in them. Three `Purpose` texts also contain old names. A delta cannot change a `Purpose`, so these are edited directly in `openspec/specs/`.

The scenario title "Later Length" in `field-boundaries` stays, because OpenSpec does not accept a renamed scenario in a modified requirement.

## Resource impact

None. The change affects no layout, buffer, or generated algorithm. Symbol names in debug information change.

## Risks / Trade-offs

- [A replacement could change a test expectation unnoticed] → The final check compares the old and new tests with all names normalized. Only names may differ.
- [A member before `<` can be read as a class template of the same name, if a `>` follows in the same expression: GCC 15.2 rejects `*source.value < used || *source.value > ...` in `parser::find_region`, because `polyglot::value` is now a template, while MSVC accepts it] → The comparison is written as `used > *source.value`, `NAMING.md` states the rule, and task 6.4 compiles every public header with GCC.
- [A local variable can hide a type of the same name, for example `length`] → The compiler reports it if the type is used in that scope. The alias or the variable then gets a more specific name.
- [A global alias in an example, such as `signal`, can collide with a C function] → The examples of `README.md` are compiled as written.
- [Nothing checks the rules automatically] → The independent review checks new code against `NAMING.md`, because `AGENTS.md` requires it.

## Migration Plan

Code that uses the library must change its names in one step. `polyglot-at` links the library but uses none of its names in code yet. A rollback is a revert of the merge commit.

## Found Along the Way

These existed before the change and are not fixed in it:

- `schema/fields/framing.hpp` has the misspelled comment "Delimetr field".
- `codec/ascii_hexadecimal.hpp`: a lambda parameter `bytes` hides the outer one, which GCC reports under `-Wshadow`.
- `codec/ascii_binary.hpp`: MSVC reports unreachable code (C4702) at `/W4`.
- `README.md` and the specs write `match::equals<Id, Value>`, while the code names the second parameter `Expected`.
