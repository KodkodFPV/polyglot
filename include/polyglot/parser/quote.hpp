#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <string_view>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/policy/split.hpp>

#include "region.hpp"


namespace polyglot::detail
{
  // Returns the quote with the longest opening marker at the start of an element, or null.
  template<typename SplitPolicy, typename... Quotes>
  const split::active_quote* find_quote(std::span<const std::uint8_t> bytes, const split::quoted<SplitPolicy, Quotes...>&)
  {
    const split::active_quote* longest = nullptr;

    auto select = [&](const split::active_quote& quote)
    {
      if (matches(bytes, 0, quote.open) && (!longest || quote.open.size() > longest->open.size()))
        longest = &quote;
    };

    (select(Quotes::active), ...);

    return longest;
  }

  // Returns the width of the escape or closing marker that is escaped at the cursor, or zero. An empty escape never matches.
  inline std::size_t escaped_width(std::span<const std::uint8_t> bytes, std::size_t cursor, const split::active_quote& quote)
  {
    if (!matches(bytes, cursor, quote.escape))
      return 0;

    cursor += quote.escape.size();

    if (matches(bytes, cursor, quote.escape))
      return quote.escape.size();

    return matches(bytes, cursor, quote.close) ? quote.close.size() : 0;
  }

  // Returns the size of the enclosure that the quote opens at the start of the bytes, both markers included.
  inline std::expected<std::size_t, err::id> find_enclosure(std::span<const std::uint8_t> bytes, const split::active_quote& quote)
  {
    for (std::size_t cursor = quote.open.size(); cursor < bytes.size();)
    {
      // An escaped sequence is content and is consumed atomically.
      if (const auto escaped = escaped_width(bytes, cursor, quote); escaped > 0)
        cursor += quote.escape.size() + escaped;
      else if (matches(bytes, cursor, quote.close))
        return cursor + quote.close.size();
      else
        ++cursor;
    }

    // The content is complete, so the enclosure can no longer be closed.
    return std::unexpected(err::id::field_invalid_quote);
  }

  // Copies a text without the escapes of its quote. Without a quote, it is copied as it is.
  inline std::expected<std::string_view, err::id> copy_text(std::string_view text, const split::active_quote* quote, std::span<char> output)
  {
    const std::span bytes{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};

    std::size_t size = 0;
    for (std::size_t cursor = 0; cursor < bytes.size();)
    {
      const auto escaped = quote ? escaped_width(bytes, cursor, *quote) : 0;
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
