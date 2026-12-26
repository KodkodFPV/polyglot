#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <algorithm>
#include <ranges>
#include <array>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/policy/size.hpp>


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

  // Moves through the input of one element and knows what may end it. It knows bytes, but no elements of a schema.
  // A search returns frame_not_ready as long as more input could change its result.
  class reader
  {
  public:
    using byte_view     = std::span<const std::uint8_t>;
    using sequence_view = std::span<const byte_view>;

    // So far away that no movement brings it within reach.
    static constexpr std::size_t unbounded = std::numeric_limits<std::size_t>::max();

    // The input may reach beyond the end. Overflow is reported when an element cannot fit that end.
    constexpr explicit reader(byte_view input, std::size_t end = unbounded, err::id overflow = err::id::field_invalid_size)
      : m_input{input}
      , m_end{end}
      , m_overflow{overflow}
    {

    }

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

    constexpr void set_overflow(err::id overflow)
    {
      m_overflow = overflow;
    }
    // ============

    // State
    constexpr std::size_t position() const
    {
      return m_position;
    }

    constexpr bool is_finished() const
    {
      return m_end == 0;
    }

    constexpr bool has_endings() const
    {
      return m_endings != nullptr;
    }
    // =====

    // Movement
    // The bytes must have arrived.
    constexpr void advance(std::size_t count)
    {
      m_input = m_input.subspan(count);
      m_position += count;
      m_end -= count;
    }

    constexpr std::expected<byte_view, err::id> take(std::size_t count)
    {
      if (count > m_end)
        return std::unexpected(m_overflow);

      if (count > m_input.size())
        return std::unexpected(err::id::frame_not_ready);

      const auto bytes = m_input.first(count);
      advance(count);

      return bytes;
    }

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

      for (auto cursor = rest();; cursor.advance(1))
      {
        const auto found = cursor.ends();
        if (!found)
          return std::unexpected(found.error());

        if (*found)
          return take(cursor.position());

        if (cursor.available().empty())
          return std::unexpected(err::id::frame_not_ready);
      }
    }

    // Takes the enclosure that the quote opens here, and returns its interior.
    constexpr std::expected<byte_view, err::id> take_enclosure(const size::active_quote& quote)
    {
      auto cursor = rest();
      cursor.advance(quote.open.size());

      for (;;)
      {
        const auto escaped = cursor.escaped_width(quote);
        if (!escaped)
          return std::unexpected(escaped.error());

        // An escaped sequence is content and is consumed atomically.
        if (*escaped > 0)
        {
          cursor.advance(quote.escape.size() + *escaped);
          continue;
        }

        const auto closes = cursor.stands(quote.close);
        if (!closes)
          return std::unexpected(closes.error());

        if (*closes)
          break;

        // Nothing is left to read, and there is no room for the closing marker.
        if (cursor.available().empty())
          return std::unexpected(err::id::field_invalid_quote);

        cursor.advance(1);
      }

      const auto interior = m_input.first(cursor.position()).subspan(quote.open.size());
      advance(cursor.position() + quote.close.size());

      return interior;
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

    // Returns the entry with the longest sequence that stands here, or null.
    template<typename Entry, std::size_t N>
    constexpr std::expected<const Entry*, err::id> find_longest(const std::array<Entry, N>& entries, byte_view Entry::* sequence) const
    {
      const Entry* longest = nullptr;

      for (const auto& entry : entries)
      {
        const auto found = stands(entry.*sequence);

        // A sequence that is still incomplete is longer than every complete one.
        if (!found)
          return std::unexpected(found.error());

        if (*found && (!longest || (entry.*sequence).size() > (longest->*sequence).size()))
          longest = &entry;
      }

      return longest;
    }

    // Returns the width of the escape or closing marker that is escaped here, or zero.
    constexpr std::expected<std::size_t, err::id> escaped_width(const size::active_quote& quote) const
    {
      if (quote.escape.empty())
        return 0;

      for (const auto sequence : std::array{quote.escape, quote.close})
      {
        const auto escaped = stands(quote.escape, sequence);
        if (!escaped)
          return std::unexpected(escaped.error());

        if (*escaped)
          return sequence.size();
      }

      return 0;
    }
    // ========================

  private:
    byte_view     m_input;                                     // Arrived bytes from the position on, up to the end of the reserved ones.
    std::size_t   m_position = 0;
    std::size_t   m_end      = unbounded;                      // Permitted end, counted from the position.
    std::size_t   m_reserved = 0;                              // Bytes behind this element that belong to its successors.
    err::id       m_overflow = err::id::field_invalid_size;
    const ending* m_endings  = nullptr;

  private:
    // The arrived bytes before the end.
    constexpr byte_view available() const
    {
      return m_input.first(std::min(m_end, m_input.size()));
    }

    // Looks behind the reserved bytes, which the end does not count. They may not have arrived yet.
    constexpr reader behind(std::size_t reserved) const
    {
      auto result = *this;
      result.m_input = m_input.subspan(std::min(reserved, m_input.size()));

      return result;
    }

    // Do both sequences stand here, one after the other?
    constexpr std::expected<bool, err::id> stands(byte_view first, byte_view second = {}) const
    {
      if (first.size() + second.size() > m_end)
        return false;

      const auto bytes = available();
      const auto [arrived, missing] = std::ranges::mismatch(bytes, first);
      if (missing == first.end())
      {
        if (second.empty())
          return true;

        auto next = *this;
        next.advance(first.size());

        return next.stands(second);
      }

      if (arrived == bytes.end())
        return std::unexpected(err::id::frame_not_ready);

      return false;
    }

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
