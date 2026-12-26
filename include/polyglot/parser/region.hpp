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
  // A sequence that may end an element, and the ones of the containers further out.
  struct ending
  {
    using byte_view = std::span<const std::uint8_t>;

    byte_view     sequence{};
    std::size_t   reserved = 0;       // Reserved bytes of the region that stand behind the sequence instead of before it.
    const ending* outer    = nullptr;
  };

  // The bytes that arrived for one element, the end it must not cross, and the sequences that may end it earlier.
  struct region
  {
    using byte_view = std::span<const std::uint8_t>;

    static constexpr std::size_t unbounded = std::numeric_limits<std::size_t>::max();

    byte_view     arrived{};                              // Arrived bytes from this element's start, up to the end of the reserved ones.
    std::size_t   end      = unbounded;                   // Permitted end offset from the same start.
    err::id       overflow = err::id::field_invalid_size; // Fault reported when an element cannot fit that end.
    std::size_t   reserved = 0;                           // Bytes after the element that belong to its successors.
    const ending* endings  = nullptr;

    // The arrived bytes that the element may use.
    constexpr byte_view available() const
    {
      return arrived.first(std::min(end, arrived.size()));
    }

    constexpr std::expected<byte_view, err::id> take(std::size_t count) const
    {
      if (count > end)
        return std::unexpected(overflow);

      if (count > arrived.size())
        return std::unexpected(err::id::frame_not_ready);

      return arrived.first(count);
    }

    // The region behind the first bytes, which must have arrived.
    constexpr region from(std::size_t offset) const
    {
      auto rest = *this;
      rest.arrived = arrived.subspan(offset);
      rest.end = end == unbounded ? unbounded : end - offset;

      return rest;
    }

    // The region without its last bytes, which a known end must have room for.
    constexpr region before(std::size_t suffix) const
    {
      auto rest = *this;
      rest.end = end == unbounded ? unbounded : end - suffix;
      rest.reserved += suffix;

      return rest;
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

  // Do both sequences stand one after the other at the cursor? As long as more input decides that, the frame is not ready.
  constexpr std::expected<bool, err::id> stands(const region& region, std::size_t cursor, std::span<const std::uint8_t> first, std::span<const std::uint8_t> second = {})
  {
    if (first.size() + second.size() > region.end - cursor)
      return false;

    const auto available = region.available();
    const auto arrived = available.subspan(std::min(cursor, available.size()));
    const auto head = arrived.first(std::min(first.size(), arrived.size()));
    const auto tail = arrived.subspan(head.size(), std::min(second.size(), arrived.size() - head.size()));

    if (!std::ranges::equal(head, first.first(head.size())) || !std::ranges::equal(tail, second.first(tail.size())))
      return false;

    if (head.size() + tail.size() < first.size() + second.size())
      return std::unexpected(err::id::frame_not_ready);

    return true;
  }

  // The region together with its reserved bytes. The sequences that may end it stand there.
  constexpr region whole_region(const region& region)
  {
    auto whole = region;
    whole.end = region.end == region::unbounded ? region::unbounded : region.end + region.reserved;

    return whole;
  }

  // Can the content end at the start of this region?
  constexpr std::expected<bool, err::id> ends(const region& rest)
  {
    if (rest.end == 0)
      return true;

    const auto whole = whole_region(rest);

    std::expected<bool, err::id> result = false;
    for (const auto* ending = rest.endings; ending; ending = ending->outer)
    {
      const auto found = stands(whole, rest.reserved - ending->reserved, ending->sequence);
      if (found && *found)
        return true;

      if (!found)
        result = found;
    }

    return result;
  }

  // Returns the size of an element that reaches to the first sequence that may end it, or to the known end.
  constexpr std::expected<std::size_t, err::id> find_end(const region& region)
  {
    const auto whole = whole_region(region);
    const auto bytes = whole.available();

    std::size_t end = region.end;
    std::size_t undecided = region::unbounded; // The first end that more input could still show.

    for (const auto* ending = region.endings; ending; ending = ending->outer)
    {
      const auto reserved = region.reserved - ending->reserved;

      // The search stops at the first occurrence, or at the first incomplete one.
      std::size_t cursor = 0;
      auto found = stands(whole, cursor, ending->sequence);
      while (found && !*found && cursor < bytes.size())
        found = stands(whole, ++cursor, ending->sequence);

      if (!found)
        undecided = std::min(undecided, cursor - std::min(cursor, reserved));
      else if (*found && cursor < reserved)
        return std::unexpected(region.overflow);
      else if (*found)
        end = std::min(end, cursor - reserved);
    }

    if (undecided < end)
      return std::unexpected(err::id::frame_not_ready);

    return end;
  }
}
