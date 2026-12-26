#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <ranges>
#include <array>
#include <string_view>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/policy/size.hpp>

#include "region.hpp"


namespace polyglot::detail
{
  // Do both sequences stand one after the other at the cursor? As long as more input decides that, the frame is not ready.
  inline std::expected<bool, err::id> stands(region region, std::size_t cursor, std::span<const std::uint8_t> first, std::span<const std::uint8_t> second = {})
  {
    if (first.size() + second.size() > region.end - cursor)
      return false;

    const auto arrived = region.available.subspan(cursor);
    const auto head = arrived.first(std::min(first.size(), arrived.size()));
    const auto tail = arrived.subspan(head.size(), std::min(second.size(), arrived.size() - head.size()));

    if (!std::ranges::equal(head, first.first(head.size())) || !std::ranges::equal(tail, second.first(tail.size())))
      return false;

    if (head.size() + tail.size() < first.size() + second.size())
      return std::unexpected(err::id::frame_not_ready);

    return true;
  }

  // Returns the quote with the longest opening marker at the start of an element, or null.
  inline std::expected<const size::active_quote*, err::id> find_quote(region region, std::span<const size::active_quote> quotes)
  {
    const size::active_quote* longest = nullptr;

    for (const auto& quote : quotes)
    {
      const auto opens = stands(region, 0, quote.open);

      // A marker that is still incomplete is longer than every complete one.
      if (!opens)
        return std::unexpected(opens.error());

      if (*opens && (!longest || quote.open.size() > longest->open.size()))
        longest = &quote;
    }

    return longest;
  }

  // Returns the width of the escape or closing marker that is escaped at the cursor, or zero.
  inline std::expected<std::size_t, err::id> escaped_width(region region, std::size_t cursor, const size::active_quote& quote)
  {
    if (quote.escape.empty())
      return 0;

    for (const auto sequence : std::array{quote.escape, quote.close})
    {
      const auto escaped = stands(region, cursor, quote.escape, sequence);
      if (!escaped)
        return std::unexpected(escaped.error());

      if (*escaped)
        return sequence.size();
    }

    return 0;
  }

  // Returns the size of the enclosure that the quote opens at the start of the region, both markers included.
  inline std::expected<std::size_t, err::id> find_enclosure(region region, const size::active_quote& quote)
  {
    for (std::size_t cursor = quote.open.size();;)
    {
      const auto escaped = escaped_width(region, cursor, quote);
      if (!escaped)
        return escaped;

      // An escaped sequence is content and is consumed atomically.
      if (*escaped > 0)
      {
        cursor += quote.escape.size() + *escaped;
        continue;
      }

      const auto closes = stands(region, cursor, quote.close);
      if (!closes)
        return std::unexpected(closes.error());

      if (*closes)
        return cursor + quote.close.size();

      // Nothing is left to read, and the region has no room for the closing marker.
      if (cursor == region.available.size())
        return std::unexpected(err::id::field_invalid_quote);

      ++cursor;
    }
  }

  // Copies a text without the escapes of its quote. Without a quote, it is copied as it is.
  inline std::expected<std::string_view, err::id> copy_text(std::string_view text, const size::active_quote* quote, std::span<char> output)
  {
    const std::span bytes{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    const auto region = complete_region(bytes);

    std::size_t size = 0;
    for (std::size_t cursor = 0; cursor < bytes.size();)
    {
      const auto escaped = quote ? escaped_width(region, cursor, *quote).value_or(0) : 0; // A complete region has no open question.
      if (escaped > 0)
        cursor += quote->escape.size();

      const auto sequence = bytes.subspan(cursor, std::max<std::size_t>(escaped, 1));
      if (sequence.size() > output.size() - size)
        return std::unexpected(err::id::codec_value_out_of_range);

      std::ranges::copy(sequence, output.subspan(size).begin());
      cursor += sequence.size();
      size += sequence.size();
    }

    return std::string_view{output.data(), size};
  }
}
