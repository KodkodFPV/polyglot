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
#include "storage.hpp"
#include "framing.hpp"


namespace polyglot::detail
{
  // Elements
  template<typename Policy>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, storage<polyglot::bytes<Policy>>& result)
  {
    result.value = bytes;

    return std::nullopt;
  }

  template<typename T, typename Policy, typename Codec>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, storage<value<T, Policy, Codec>>& result)
  {
    auto decoded = Codec{}.decode(bytes);
    if (!decoded)
      return decoded.error();

    result.value = std::move(*decoded);

    return std::nullopt;
  }

  template<typename T, typename Policy, typename... Cases>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, storage<enumeration<T, Policy, Cases...>>& result)
  {
    for (const auto& entry : enumeration<T, Policy, Cases...>::entries)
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

      result.value = entry.value;

      return std::nullopt;
    }

    return err::id::field_invalid_enum;
  }

  // The content of an element that is not divided. Its end is found first, and the bytes before it are interpreted at once.
  template<typename Element>
    requires (!concepts::is_divided<Element>)
  std::optional<err::id> parse_content(reader& content, storage<Element>& result)
  {
    const auto bytes = content.take_rest();
    if (!bytes)
      return bytes.error();

    // A missing terminator is reported before the errors of the value.
    if constexpr (traits::is_size_policy_terminated<typename Element::size_policy_type>)
      if (content.is_finished())
        return err::id::field_invalid_terminator;

    return decode(*bytes, result);
  }
  // ========

  // Clearing an omitted or unreached position must not leave an earlier result visible.
  template<typename Element>
  constexpr void clear(storage<Element>& result)
  {
    if constexpr (requires { result.value; })
    {
      result.value.reset();

      if constexpr (is_text<storage<Element>>)
        result.quote = nullptr;
    }
    else if constexpr (requires { result.count; })
    {
      result.count = 0;

      for (auto& child : result.elements)
        clear(child);
    }
    else if constexpr (requires { result.members; })
      std::apply([](auto&... members) { (clear(members), ...); }, result.members);
  }

  // Gives the quote to every text of a parsed result. A text inside an inner enclosure already has its own.
  template<typename Element>
  constexpr void set_quote(storage<Element>& result, const size::active_quote& quote)
  {
    if constexpr (is_text<storage<Element>>)
    {
      if (!result.quote)
        result.quote = &quote;
    }
    else if constexpr (requires { result.count; })
    {
      for (auto& child : std::span{result.elements}.first(result.count))
        set_quote(child, quote);
    }
    else if constexpr (requires { result.members; })
      std::apply([&](auto&... members) { (set_quote(members, quote), ...); }, result.members);
  }
}
