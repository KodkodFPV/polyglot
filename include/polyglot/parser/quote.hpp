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
  // The enclosure at the start of an element; all sizes are zero when there is none.
  struct enclosure
  {
    std::size_t open  = 0; // Width of the opening marker.
    std::size_t close = 0; // Width of the closing marker.
    std::size_t size  = 0; // Whole enclosure, both markers included.
  };

  template<typename SplitPolicy, typename... Quotes>
  std::expected<enclosure, err::id> find_enclosure(std::span<const std::uint8_t> bytes, const split::quoted<SplitPolicy, Quotes...>&)
  {
    std::span<const std::uint8_t> open;
    std::span<const std::uint8_t> close;
    std::span<const std::uint8_t> escape;

    // The longest marker at the element start opens the enclosure.
    auto select = [&]<typename Quote>()
    {
      if (Quote::open.size() > open.size() && matches(bytes, 0, Quote::open))
      {
        open = Quote::open;
        close = Quote::close;
        escape = Quote::escape;
      }
    };

    (select.template operator()<Quotes>(), ...);

    if (open.empty())
      return enclosure{};

    for (std::size_t cursor = open.size(); cursor < bytes.size();)
    {
      // An escaped escape or closing marker is content and is consumed atomically. An empty escape never matches.
      const bool escaped = matches(bytes, cursor, escape);

      if (escaped && matches(bytes, cursor + escape.size(), escape))
        cursor += 2 * escape.size();
      else if (escaped && matches(bytes, cursor + escape.size(), close))
        cursor += escape.size() + close.size();
      else if (matches(bytes, cursor, close))
        return enclosure{open.size(), close.size(), cursor + close.size()};
      else
        ++cursor;
    }

    // The content is complete, so the enclosure can no longer be closed.
    return std::unexpected(err::id::field_invalid_quote);
  }
}
