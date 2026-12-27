#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <string_view>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/policy/size.hpp>

#include "cursor.hpp"


namespace polyglot::detail
{
  // Returns the width of the escape or closing marker that is escaped here, or zero.
  constexpr std::expected<std::size_t, err::id> escaped_width(const cursor& input, const size::active_quote& quote)
  {
    if (quote.escape.empty())
      return 0;

    for (const auto sequence : std::array{quote.escape, quote.close})
    {
      const auto escaped = input.stands(quote.escape, sequence);
      if (!escaped)
        return std::unexpected(escaped.error());

      if (*escaped)
        return sequence.size();
    }

    return 0;
  }

  // Takes the enclosure that the quote opens here, and returns its interior.
  constexpr std::expected<std::span<const std::uint8_t>, err::id> take_enclosure(cursor& input, const size::active_quote& quote)
  {
    auto probe = input;
    probe.advance(quote.open.size());

    for (;;)
    {
      const auto escaped = escaped_width(probe, quote);
      if (!escaped)
        return std::unexpected(escaped.error());

      // An escaped sequence is content and is consumed atomically.
      if (*escaped > 0)
      {
        probe.advance(quote.escape.size() + *escaped);
        continue;
      }

      const auto closes = probe.stands(quote.close);
      if (!closes)
        return std::unexpected(closes.error());

      if (*closes)
        break;

      // Nothing is left to read, and there is no room for the closing marker.
      if (probe.available().empty())
        return std::unexpected(err::id::field_invalid_quote);

      probe.advance(1);
    }

    const auto width = probe.position() - input.position();
    const auto interior = input.available().first(width).subspan(quote.open.size());
    input.advance(width + quote.close.size());

    return interior;
  }

  // Copies a text without the escapes of its quote. Without a quote, it is copied as it is.
  inline std::expected<std::string_view, err::id> copy_text(std::string_view text, const size::active_quote* quote, std::span<char> output)
  {
    const std::span bytes{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    cursor input{bytes, bytes.size()};

    std::size_t size = 0;
    while (!input.is_finished())
    {
      const auto escaped = quote ? escaped_width(input, *quote).value_or(0) : 0; // A complete input has no open question.
      if (escaped > 0)
        input.advance(quote->escape.size());

      const auto sequence = *input.take(std::max<std::size_t>(escaped, 1));
      if (sequence.size() > output.size() - size)
        return std::unexpected(err::id::codec_value_out_of_range);

      std::ranges::copy(sequence, output.subspan(size).begin());
      size += sequence.size();
    }

    return std::string_view{output.data(), size};
  }
}
