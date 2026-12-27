#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <algorithm>
#include <array>
#include <string_view>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/parser/cursor.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/check/wire_size.hpp>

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

  template<typename Element>
  inline constexpr bool is_text_value = false;

  template<typename SizePolicy, typename Codec>
  inline constexpr bool is_text_value<value<std::string_view, SizePolicy, Codec>> = true;

  // Puts an escape before every escape and closing marker between start and the position.
  inline void escape_text(output& result, std::size_t start)
  {
    const auto* quote = result.quote();
    if (!quote || quote->escape.empty())
      return;

    // Returns the width of the escape or closing marker that stands here, or zero. The whole text has been written, so the answer is known.
    auto measure = [&](const cursor& text) -> std::size_t
    {
      for (const auto sequence : std::array{quote->escape, quote->close})
        if (text.stands(sequence).value_or(false))
          return sequence.size();

      return 0;
    };

    const auto size = result.position() - start;

    std::size_t count = 0;
    for (cursor text{result.written(start, start + size), size}; !text.is_finished();)
    {
      const auto width = measure(text);
      count += width > 0;
      text.advance(std::max<std::size_t>(width, 1));
    }

    result.skip(count * quote->escape.size());

    const auto bytes = result.written(start, result.position());
    if (bytes.size() == size) // Nothing to escape, or no room for it.
      return;

    // The text moves to the end of its room and is copied back from there. The target reaches the source only behind the last escape.
    std::ranges::copy_backward(bytes.first(size), bytes.end());

    auto target = bytes.begin();
    for (cursor text{bytes.last(size), size}; !text.is_finished();)
    {
      const auto width = measure(text);
      if (width > 0)
        target = std::ranges::copy(quote->escape, target).out;

      // One by one, because the target may be the source.
      for (const auto byte : *text.take(std::max<std::size_t>(width, 1)))
        *target++ = byte;
    }
  }

  // The element that writes a content of this width. A value fills the width as if its size were fixed, if its codec can write that many bytes.
  template<typename Element, std::size_t Width>
  struct sized
  {
    using type = Element;
  };

  template<typename T, typename SizePolicy, typename Codec, std::size_t Width>
    requires (Width != check::unbounded) && requires { typename value<T, size::fixed<Width>, Codec>; }
  struct sized<value<T, SizePolicy, Codec>, Width>
  {
    using type = value<T, size::fixed<Width>, Codec>;
  };

  // Each write_content() overload writes what stands between the prefix or the markers of an element.
  // Width is the exact width of this content if the schema fixes it, or unbounded.
  template<std::size_t Width, typename Element, typename Value>
    requires (!concepts::is_divided<Element>)
  void write_content(output& result, const Element&, Value&& value)
  {
    const auto converted = convert<typename accepted<Element>::type>(std::forward<Value>(value));
    if (!converted)
      return result.fail(converted.error());

    if constexpr (is_text_value<Element>)
    {
      using open_type = polyglot::value<std::string_view, size::to_region_end, typename Element::codec_type>;

      const auto start = result.position();
      result.write([&](std::span<std::uint8_t> room) { return open_type::encode(*converted, room); });
      escape_text(result, start);

      // Escapes are content, so a known width is filled behind them.
      if constexpr (Width != check::unbounded)
        result.fill(start, Width);
    }
    else
      result.write([&](std::span<std::uint8_t> room) { return sized<Element, Width>::type::encode(*converted, room); });
  }
}
