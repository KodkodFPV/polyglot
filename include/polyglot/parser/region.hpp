#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <algorithm>
#include <ranges>
#include <span>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::detail
{
  // The bytes that arrived for one element and the end it must not cross.
  struct region
  {
    using byte_view = std::span<const std::uint8_t>;

    static constexpr std::size_t unbounded = std::numeric_limits<std::size_t>::max();

    byte_view   available{};                            // Arrived bytes from this element's start, clipped to end.
    std::size_t end      = unbounded;                   // Permitted end offset from the same start.
    err::id     overflow = err::id::field_invalid_size; // Fault reported when an element cannot fit that end.

    constexpr std::expected<byte_view, err::id> take(std::size_t count) const
    {
      if (count > end)
        return std::unexpected(overflow);

      if (count > available.size())
        return std::unexpected(err::id::frame_not_ready);

      return available.first(count);
    }
  };

  // A region whose every byte has already arrived.
  constexpr region complete_region(std::span<const std::uint8_t> bytes)
  {
    return region{bytes, bytes.size()};
  }

  constexpr bool matches(std::span<const std::uint8_t> bytes, std::size_t offset, std::span<const std::uint8_t> sequence)
  {
    if (sequence.empty() || offset > bytes.size() || bytes.size() - offset < sequence.size())
      return false;

    return std::ranges::equal(bytes.subspan(offset, sequence.size()), sequence);
  }
}
