#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include "output.hpp"


namespace polyglot::detail
{
  // The type that encode() of an element takes.
  template<typename Element>
  struct accepted
  {
    using type = typename Element::value_type;
  };

  template<typename SizePolicy>
  struct accepted<bytes<SizePolicy>>
  {
    using type = std::span<const std::uint8_t>;
  };

  // The types that std::in_range compares: bool and the character types are none of them.
  template<typename T>
  concept comparable_integer = std::integral<T> && !std::same_as<T, bool> && !std::same_as<T, char> && !std::same_as<T, wchar_t> && !std::same_as<T, char8_t> && !std::same_as<T, char16_t> && !std::same_as<T, char32_t>;

  template<typename T, typename Value>
  concept converts_without_narrowing = std::convertible_to<T, Value> && requires(T&& value) { Value{std::forward<T>(value)}; };

  // An integer may have another type than the field, because its value can be tested.
  template<typename Value, typename T>
  std::expected<Value, err::id> convert(T&& value)
  {
    if constexpr (comparable_integer<Value> && comparable_integer<std::remove_cvref_t<T>>)
    {
      if (!std::in_range<Value>(value))
        return std::unexpected(err::id::codec_value_out_of_range);

      return static_cast<Value>(value);
    }
    else
    {
      static_assert(converts_without_narrowing<T, Value>, "writer: value must convert to the type of its field without narrowing");

      return Value(std::forward<T>(value));
    }
  }

  // Each write_content() overload writes what stands between the prefix or the markers of an element.
  template<typename Element, typename Value>
    requires (!concepts::is_divided<Element>)
  void write_content(output& result, const Element&, Value&& value)
  {
    const auto converted = convert<typename accepted<Element>::type>(std::forward<Value>(value));
    if (!converted)
      return result.fail(converted.error());

    result.write([&](std::span<std::uint8_t> room) { return Element::encode(*converted, room); });
  }
}
