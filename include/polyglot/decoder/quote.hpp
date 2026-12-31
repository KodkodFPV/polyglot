#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <string_view>
#include <span>
#include <expected>

#include <polyglot/error.hpp>
#include <polyglot/frame_data/error.hpp>

#include <polyglot/schema/policy/size.hpp>

#include "cursor.hpp"


namespace polyglot::detail
{
  //! Returns the width of the escape or closing marker that is escaped here, or zero.
  constexpr std::expected<std::size_t, error> escaped_width(const cursor& input, const size::active_quote& quote)
  {
    if (quote.escape.empty())
      return 0;

    for (const auto sequence : quote.escapable())
    {
      const auto escaped = input.stands(quote.escape, sequence);
      if (!escaped)
        return std::unexpected(escaped.error());

      if (*escaped)
        return sequence.size();
    }

    return 0;
  }

  //! Copies a text without the escapes of its quote. Without a quote, it is copied as it is.
  inline std::expected<std::string_view, data_error> copy_text(std::string_view text, const size::active_quote* quote, std::span<char> output)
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
        return std::unexpected(err::data::output_buffer_too_small);

      std::ranges::copy(sequence, output.subspan(size).begin());
      size += sequence.size();
    }

    return std::string_view{output.data(), size};
  }
}
