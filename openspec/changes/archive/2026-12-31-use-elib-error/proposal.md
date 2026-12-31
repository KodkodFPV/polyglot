# Proposal

## Why

Layers on top of polyglot pass its errors, their own, and those of the application to one place. A bare `err::id` carries neither its origin nor a text, and its value 0 reads as success elsewhere. elib already has types for this: `elib::error<Enum>` and `elib::error_code_ext`.

## What Changes

- polyglot depends on elib and uses only `<elib/error.h>`. It takes the target `elib::elib` of the enclosing project, or fetches the tag `v2.10.0` of `https://github.com/senkivvadym/elib`. CMake 3.25 is required.
- **BREAKING**: `polyglot::error`, an alias of `elib::error<err::id>`, replaces `err::id` as the error type of all calls and codecs.
- The IDs start at 1. Each has a text, and all share one context, `0x504C4754` ("PLGT").

```cpp
if (const auto consumed = decoder.process(input); !consumed)
{
  log(consumed.error().message());
  report(consumed.error()); // takes an elib::error_code_ext
}
```

Applications must change three places:

- A codec returns `std::expected<..., polyglot::error>`; otherwise it is rejected.
- Code that names `std::expected<..., err::id>` for a result uses the new type.
- Code that needs the ID itself calls `value()`: `switch (result.error())` becomes `switch (result.error().value())`.

**Out of scope:** other parts of elib, so `std::expected`, `std::optional`, and `std::span` stay; new error IDs; callbacks for errors; anything specific to AT commands.

## Capabilities

### New Capabilities

- `errors`: the error type of all calls, and the number, text, and context of an error.

### Modified Capabilities

- `value-codecs`: the result types of the codec contract.

## Impact

- `error.hpp`, and the error type in about 25 headers and in the tests.
- `CMakeLists.txt` and `cmake/CompileChecks.cmake`.
- `AGENTS.md`: the rule about external libraries, and a style example with the old type.
- `README.md` and `docs/groups.dox`.
