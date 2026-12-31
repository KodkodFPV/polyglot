# Design

## Context

See `proposal.md` for the motivation. The error type stands in the signatures of 24 headers, but most function bodies only return or compare an ID. `elib::error<Enum>` accepts both without a conversion in the source: it is constructed implicitly from the enumeration and compares with it.

The library called elib is a static library with four source files. polyglot needs only its header `<elib/error.h>`, which includes nothing but standard headers.

## Goals / Non-Goals

**Goals:**

- One error type in all signatures, so that no internal boundary needs a conversion.
- An error inside polyglot stays as small as an ID.

**Non-Goals:**

- Codecs and callbacks that return errors of the application.

## Decisions

### `elib::error<err::id>`, not `elib::error_code_ext`

The typed error already gives the text, and it converts to `error_code_ext` with the number, the text, and the context wherever an application needs that. Inside polyglot it is cheaper (GCC and MSVC, x64):

| Size in bytes | `elib::error<err::id>` | `elib::error_code_ext` |
| :-- | --: | --: |
| The error | 1 | 24 |
| `std::optional` of it | 2 | 32 |
| `std::expected<std::size_t, ...>` | 16 | 32 |

`error_code_ext` would also place all texts into every program, because it reads the text when an error is made, and a `switch` over its number gets no warning about a missing ID. Its only advantage is that it can carry errors of the application through `process()`, which is not a goal.

### The same type everywhere, also internally

Internal functions, stored errors, and `is_valid()` of the codecs use the new type too. A bare ID inside and a typed error outside would need a rule for where the border is.

### The alias `polyglot::error`

The full name stands more than 100 times in the headers, and `NAMING.md` allows an alias for a repeated type. `err::error` would say the same word twice, and `err::reason` would hide that it is what `error()` returns. An alias makes no new type, so an application may write either name.

A local variable named `error` would hide the alias. The three in the library are named `result`.

The three lambdas for `transform_error` in `framing.hpp` and `size.hpp` need an explicit return type. Without it, the result has the error type `err::id`.

### Everything about an ID in `error.hpp`

`error.hpp` holds the enumeration, the constant `err::context`, the alias, and the specialization of `elib::error_traits`. It is the only header that includes `<elib/error.h>`; the others get the type through it. The specialization must be visible wherever an ID is, since a program that uses the primary template first is ill-formed.

```cpp
namespace elib
{
  template<>
  struct error_traits<polyglot::err::id>
  {
    static constexpr std::uint32_t context = polyglot::err::context;

    static constexpr std::string_view message(polyglot::err::id value) noexcept
    {
      using enum polyglot::err::id;

      switch (value)
      {
        case field_invalid_start: return "invalid start marker";
        // every other ID, without a default
      }

      return {};
    }
  };
}
```

It stands inside `namespace elib`, because Doxygen does not find the scope of `struct elib::error_traits<...>`.

The specialization has no `ok_value`. elib then takes 0, which is no ID, so a default `elib::error<err::id>` is a success without a text. polyglot never makes one.

### A missing text is found twice

A `switch` without `default` lets GCC report a missing ID with `-Wswitch`. MSVC says nothing at `/W4`. A test therefore reads the text of every number from 1 to the last ID, `content_unknown`. Only GCC finds an ID that is added behind the last one, and CI runs it with warnings as errors.

### Dependency by target, otherwise by tag

```cmake
include(FetchContent)

if(NOT TARGET elib::elib)
  FetchContent_Declare(elib
    GIT_REPOSITORY https://github.com/senkivvadym/elib.git
    GIT_TAG v2.10.0
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(elib)
endif()
```

An enclosing project with its own elib decides about the version, so a program never holds two of them. The condition names `elib::elib`, because `add_subdirectory` and `find_package` both provide this target, while an installed elib has no target `elib`.

A branch instead of a tag would let a commit to elib break a build of polyglot that has not changed. The address is the current one: `svadum/elib` only redirects to it, and the redirect would end if someone else took the old name.

The `compile_fail` tests call the compiler without CMake targets. They exist only in a build of polyglot itself. Their command gets `${elib_SOURCE_DIR}/include`.

### Tests

- `tests/error.cpp` covers the IDs, texts, and common codes.
- `tests/schema_constraints.cpp` already checks a `value`, a `length`, a `checksum`, and a prefix with one codec each. A codec with the bare ID joins them.
- Catch2 prints an enumeration as a number, but it would print `elib::error` as `{?}`. A `Catch::StringMaker` in `tests/error_text.hpp` prints the text instead. Every test file that compares `error()` itself must include it, because different definitions in one program are not allowed. A comparison of a whole `std::expected` does not use it.
- The codec in `tests/compile_fail/schema.cpp` needs the new type. Otherwise the codec is rejected first, and the expected diagnostic does not appear.

## Risks / Trade-offs

- [elib treats its own warnings as errors, so a newer compiler can break the build of the tag] → An enclosing project can provide a newer elib, and the tag can be raised here.
- [Configuring needs the network, unless the enclosing project has elib] → `FETCHCONTENT_SOURCE_DIR_ELIB` takes a local copy.
- [An enclosing project has elib before 2.9.0] → The compiler reports the missing `<elib/error.h>`. `README.md` names the version.
- [Every program with polyglot also builds four source files of elib] → The linker takes nothing from them, because polyglot uses only a header.
- [An application with its own install rules also installs elib, because elib has some and polyglot has none] → Accepted: `EXCLUDE_FROM_ALL` would prevent it, but needs CMake 3.28.
- [Resources] → The result types keep their size, there is no heap, and the texts enter a program only if it reads one or converts an error to `error_code_ext`.
