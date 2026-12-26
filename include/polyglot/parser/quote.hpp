#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <string_view>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/policy/size.hpp>

#include "reader.hpp"


namespace polyglot::detail
{
  // Copies a text without the escapes of its quote. Without a quote, it is copied as it is.
  inline std::expected<std::string_view, err::id> copy_text(std::string_view text, const size::active_quote* quote, std::span<char> output)
  {
    const std::span bytes{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    reader input{bytes, bytes.size()};

    std::size_t size = 0;
    while (!input.is_finished())
    {
      const auto escaped = quote ? input.escaped_width(*quote).value_or(0) : 0; // A complete input has no open question.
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
