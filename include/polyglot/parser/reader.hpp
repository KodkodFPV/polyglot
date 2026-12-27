#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include "cursor.hpp"


namespace polyglot::detail
{
  // What stands where a position of a container may start or end.
  enum class place
  {
    content,
    separator,
    end
  };

  // A sequence that may end an element, and the ones of the containers further out.
  struct ending
  {
    std::span<const std::uint8_t> sequence{};
    std::size_t                   reserved = 0;       // Reserved bytes of the reader that stand behind the sequence instead of before it.
    const ending*                 outer    = nullptr;
  };

  // A cursor over the input of one element that also knows what may end it. It knows bytes, but no elements of a schema.
  class reader : public cursor
  {
  public:
    using sequence_view = std::span<const byte_view>;

    using cursor::cursor;

    // Other limits. Each reader starts at the position of this one and counts from there.
    constexpr reader rest() const
    {
      auto result = *this;
      result.m_position = 0;

      return result;
    }

    // Leaves the last bytes to the elements behind this one.
    constexpr std::expected<reader, err::id> before(std::size_t suffix) const
    {
      if (suffix > m_end)
        return std::unexpected(m_overflow);

      auto result = rest();
      result.m_reserved += suffix;
      result.m_end -= suffix;

      return result;
    }

    // Only the terminator may end this reader before its known end, which must have room for it.
    constexpr std::expected<reader, err::id> until(const ending& terminator) const
    {
      if (terminator.sequence.size() > m_end)
        return std::unexpected(m_overflow);

      auto result = rest();
      result.m_reserved = 0;
      result.m_endings = &terminator;

      return result;
    }

    // The separator stands before the reserved bytes of this reader.
    constexpr ending make_separator(byte_view sequence) const
    {
      return {sequence, m_reserved, m_endings};
    }

    // The separator may end this reader as well.
    constexpr reader with(const ending& separator) const
    {
      auto result = rest();
      result.m_endings = &separator;

      return result;
    }

    constexpr bool has_endings() const
    {
      return m_endings != nullptr;
    }
    // ============

    // Movement
    // Takes everything before the first sequence that may end this reader, or before its known end.
    constexpr std::expected<byte_view, err::id> take_rest()
    {
      if (!has_endings())
        return take(m_end);

      // An ending that already starts in the reserved bytes leaves no room for them.
      for (const auto* ending = m_endings; ending; ending = ending->outer)
      {
        const auto reserved = m_reserved - ending->reserved;
        const auto width = reserved + std::min(ending->sequence.size() - 1, m_end);
        if (!std::ranges::search(m_input.first(std::min(width, m_input.size())), ending->sequence).empty())
          return std::unexpected(m_overflow);
      }

      for (auto probe = rest();; probe.advance(1))
      {
        const auto found = probe.ends();
        if (!found)
          return std::unexpected(found.error());

        if (*found)
          return take(probe.position());

        if (probe.available().empty())
          return std::unexpected(err::id::frame_not_ready);
      }
    }
    // ========

    // Searches at the position
    // Tells what stands here. The markers may open an enclosure at this position, or behind a separator that stands here.
    // Reserved bytes stand before some ends, so an end may seem to stand inside an enclosure. The markers are therefore tested first.
    constexpr std::expected<place, err::id> find_place(byte_view separator, sequence_view here, sequence_view behind) const
    {
      if (const auto found = any_stands(separator, behind); !found || *found)
        return found.transform([](bool) { return place::separator; });

      if (const auto found = any_stands({}, here); !found || *found)
        return found.transform([](bool) { return place::content; });

      if (const auto found = ends(); !found || *found)
        return found.transform([](bool) { return place::end; });

      if (separator.empty())
        return place::content;

      return stands(separator).transform([](bool found) { return found ? place::separator : place::content; });
    }
    // ========================

  private:
    std::size_t   m_reserved = 0;       // Bytes behind this element that belong to its successors.
    const ending* m_endings  = nullptr;

  private:
    // Does one of the sequences stand behind the first one? A complete one decides, even if another is incomplete.
    constexpr std::expected<bool, err::id> any_stands(byte_view first, sequence_view sequences) const
    {
      std::expected<bool, err::id> result = false;
      for (const auto sequence : sequences)
      {
        const auto found = stands(first, sequence);
        if (found && *found)
          return true;

        if (!found)
          result = found;
      }

      return result;
    }

    // Can the content end here?
    constexpr std::expected<bool, err::id> ends() const
    {
      if (is_finished())
        return true;

      std::expected<bool, err::id> result = false;
      for (const auto* ending = m_endings; ending; ending = ending->outer)
      {
        const auto found = behind(m_reserved - ending->reserved).stands(ending->sequence);
        if (found && *found)
          return true;

        if (!found)
          result = found;
      }

      return result;
    }
  };
}
