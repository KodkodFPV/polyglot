#pragma once

#include <cstdint>
#include <cstddef>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/policy/split.hpp>

#include "region.hpp"


namespace polyglot::detail
{
  // The enclosure at the start of an element; both are zero when there is none.
  struct enclosure
  {
    std::size_t marker = 0; // Width of the opening marker, which the closing marker repeats.
    std::size_t size   = 0; // Whole enclosure, both markers included.
  };

  template<typename SplitPolicy, typename... Quotes>
  std::expected<enclosure, err::id> find_enclosure(std::span<const std::uint8_t> bytes, const split::quoted<SplitPolicy, Quotes...>&)
  {
    std::span<const std::uint8_t> marker;
    std::span<const std::uint8_t> escape;

    // The longest marker at the element start opens the enclosure.
    auto select = [&]<typename Quote>()
    {
      if (Quote::marker.size() > marker.size() && matches(bytes, 0, Quote::marker))
      {
        marker = Quote::marker;
        escape = Quote::escape;
      }
    };

    (select.template operator()<Quotes>(), ...);

    if (marker.empty())
      return enclosure{};

    for (std::size_t cursor = marker.size(); cursor < bytes.size();)
    {
      // An escaped escape or marker is content and is consumed atomically. An empty escape never matches.
      const bool escaped = matches(bytes, cursor, escape);

      if (escaped && matches(bytes, cursor + escape.size(), escape))
        cursor += 2 * escape.size();
      else if (escaped && matches(bytes, cursor + escape.size(), marker))
        cursor += escape.size() + marker.size();
      else if (matches(bytes, cursor, marker))
        return enclosure{marker.size(), cursor + marker.size()};
      else
        ++cursor;
    }

    // The content is complete, so the enclosure can no longer be closed.
    return std::unexpected(err::id::field_invalid_quote);
  }
}
