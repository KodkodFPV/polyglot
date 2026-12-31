# Naming

Polyglot follows the naming style of the C++ standard library. These rules apply to the library, tests, and examples.

| Entity | Style | Example |
| :--- | :--- | :--- |
| Namespace, file | `snake_case` | `polyglot::split`, `frame_data.hpp` |
| Class, struct, enumeration | `snake_case` | `frame_data`, `err::codec` |
| Enumerator, constant | `snake_case` | `frame_not_ready`, `field_count` |
| Concept | `snake_case` | `concepts::codec_value` |
| Type alias | `snake_case` | `value_type`, `byte_view` |
| Function, variable, parameter | `snake_case` | `find_longest()`, `consumed` |
| Public data member | `snake_case` | `value`, `count` |
| Private data member | `m_` and `snake_case` | `m_frame` |
| Template parameter of any kind | `PascalCase` | `Codec`, `MinNum`, `Id` |
| Macro | `UPPER_CASE` | `POLYGLOT_CASE_EMPTY_FRAME` |

## Nouns and verbs

- A type, a variable, or a member is a noun: `enclosure`, `boundary`.
- A function that does work starts with a verb: `find_longest()`, `get_field()`.
- A simple property stays a noun, as in the standard library: `size()`, `max_value()`.
- A check reads as a statement: `is_valid()`, `accepts_size()`.

If a type and a function would share a name, the type keeps the noun and the function gets a verb.

## Template parameters

All template parameters are `PascalCase`, including those that are values. A parameter can then be published under its own name:

```cpp
template<std::size_t From, std::size_t To, std::size_t N, concepts::codec_length Codec>
struct length : size_policy<size::fixed<N>>
{
  static constexpr std::size_t from = From;
  static constexpr std::size_t to = To;
};
```

## Type aliases

Add `_type` when the plain noun is already taken by a member, a parameter, or another type:

```cpp
using value_type = Value;
using fields_type = std::tuple<Fields...>;
```

Declare such an alias only if other code uses it or if it shortens a type that is repeated. Otherwise write the type itself.

One name has one meaning: `element_type` is an element of the schema, and `value_type` is the C++ type of a decoded value.

## Reserved and taken names

A name that is a C++ keyword gets another word instead of a trailing underscore: `enumeration`, `floating_point`.

A static member must not have the name of its class. For this reason `size::sequence` holds its bytes in `value`.

A member that shares its name with a class template must not stand directly before `<` when its object depends on a template parameter. If a `>` follows in the same expression, as in `source.value < used || source.value > limit`, GCC reads `value < ... >` as template arguments of `polyglot::value` and rejects the code; MSVC accepts it. Write `used > source.value`.

## Interfaces

An interface has no `I` prefix. Name it with the noun. Use the suffix `_base` only for a class that exists to share code.
