#pragma once

#include <cstdint>
#include <utility>
#include <algorithm>
#include <ranges>
#include <span>
#include <optional>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/traits/size_policy.hpp>

#include "reader.hpp"
#include "framing.hpp"


namespace polyglot::detail
{
  // Elements
  template<typename Policy>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, polyglot::bytes<Policy>& element)
  {
    element.value = bytes;

    return std::nullopt;
  }

  template<typename T, typename Policy, typename Codec>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, value<T, Policy, Codec>& element)
  {
    auto decoded = element.codec.decode(bytes);
    if (!decoded)
      return decoded.error();

    element.value = std::move(*decoded);

    return std::nullopt;
  }

  template<typename T, typename Policy, typename... Cases>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, enumeration<T, Policy, Cases...>& element)
  {
    for (const auto& entry : element.entries)
    {
      if constexpr (traits::is_size_policy_fixed<Policy>)
      {
        // A fixed representation is the case sequence padded with zero bytes through its width.
        if (!std::ranges::equal(bytes.first(entry.sequence.size()), entry.sequence))
          continue;
        if (!std::ranges::all_of(bytes.subspan(entry.sequence.size()), [](std::uint8_t byte) { return byte == 0; }))
          continue;
      }
      else if (!std::ranges::equal(bytes, entry.sequence))
        continue;

      element.value = entry.value;

      return std::nullopt;
    }

    return err::id::field_invalid_enum;
  }

  // The content of an element that is not divided. Its end is found first, and the bytes before it are interpreted at once.
  template<typename Element>
    requires (!concepts::is_divided<Element>)
  std::optional<err::id> parse_content(reader& content, Element& element)
  {
    const auto bytes = content.take_rest();
    if (!bytes)
      return bytes.error();

    // A missing terminator is reported before the errors of the value.
    if constexpr (traits::is_size_policy_terminated<typename Element::size_policy_type>)
      if (content.is_finished())
        return err::id::field_invalid_terminator;

    return decode(*bytes, element);
  }
  // ========

  // Clearing an omitted or unreached position must not leave an earlier result visible.
  template<typename Element>
  constexpr void clear(Element& element)
  {
    if constexpr (requires { element.value; })
    {
      element.value.reset();

      if constexpr (concepts::is_text<Element>)
        element.quote = nullptr;
    }
    else if constexpr (requires { element.count; })
    {
      element.count = 0;

      for (auto& child : element.elements)
        clear(child);
    }
    else if constexpr (requires { element.elements; })
      std::apply([](auto&... fields) { (clear(fields), ...); }, element.elements);
  }

  // Gives the quote to every text of a parsed element. A text inside an inner enclosure already has its own.
  template<typename Element>
  constexpr void set_quote(Element& element, const size::active_quote& quote)
  {
    if constexpr (concepts::is_text<Element>)
    {
      if (!element.quote)
        element.quote = &quote;
    }
    else if constexpr (requires { element.count; })
    {
      for (auto& child : std::span{element.elements}.first(element.count))
        set_quote(child, quote);
    }
    else if constexpr (requires { element.elements; })
      std::apply([&](auto&... fields) { (set_quote(fields, quote), ...); }, element.elements);
  }
}
