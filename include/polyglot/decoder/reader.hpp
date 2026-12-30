/**
 * @file
 *
 * Finds where an element ends. It knows bytes, but no elements of a schema.
 *
 * A reader stands for the bytes that one element may use. Three things tell it where they end:
 *
 * - A known end: a size, a length, or the bytes that are reserved for the elements behind this one.
 * - Sequences that may end the element: the terminator, closing marker, or separator of the element or of a container around it, or the marker that ends the frame.
 * - The quotes around the element, whose escapes hide a closing marker.
 *
 * An element inside another one gets a reader of its own, made by rest(), before(), until(), within(), over(), or with(). The outer reader then moves behind what the inner one has taken.
 */

#pragma once

#include <cstdint>
#include <cstddef>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/policy/size.hpp>

#include "cursor.hpp"
#include "quote.hpp"


namespace polyglot::detail
{
  //! A sequence that may end an element, and the ones of the containers further out.
  struct ending
  {
    std::span<const std::uint8_t> sequence{};
    std::size_t                   reserved = 0;       // Reserved bytes of the reader that stand behind the sequence instead of before it.
    const ending*                 outer    = nullptr;
  };

  //! A cursor over the input of one element that also knows what may end it. It knows bytes, but no elements of a schema.
  class reader : public cursor
  {
  public:
    using cursor::cursor;

    // Other limits
    //! The same limits, but counted from the position of this reader. All of these functions count from there.
    constexpr reader rest() const
    {
      auto result = *this;
      result.m_position = 0;

      return result;
    }

    //! Leaves the last bytes to the elements behind this one.
    constexpr std::expected<reader, err::id> before(std::size_t suffix) const
    {
      if (suffix > m_end)
        return std::unexpected(m_overflow);

      auto result = rest();
      result.m_reserved += suffix;
      result.m_end -= suffix;
      result.m_is_position = false;

      return result;
    }

    //! Only the terminator may end this reader before its known end, which must have room for it.
    constexpr std::expected<reader, err::id> until(const ending& terminator) const
    {
      if (terminator.sequence.size() > m_end)
        return std::unexpected(m_overflow);

      auto result = rest();
      result.m_reserved = 0;
      result.m_endings = &terminator;
      result.m_is_position = false;

      return result;
    }

    //! The same for the closing marker of an enclosure, which brings its escape.
    constexpr std::expected<reader, err::id> within(const size::active_quote& quote, const ending& close) const
    {
      if (close.sequence.size() > m_end)
        return std::unexpected(err::id::field_invalid_quote);

      auto result = rest();
      result.m_reserved = 0;
      result.m_endings = &close;
      result.m_quote = &quote;
      result.m_is_position = false;

      return result;
    }

    //! These bytes have arrived, and nothing else ends them. The escapes in them stay those of the enclosure around them.
    constexpr reader over(byte_view bytes) const
    {
      reader result{bytes, bytes.size()};
      result.m_quote = m_quote;

      return result;
    }

    //! The separator stands before the reserved bytes of this reader.
    constexpr ending make_separator(byte_view sequence) const
    {
      return {sequence, m_reserved, m_endings};
    }

    //! The separator may end this reader as well, which is a position between separators.
    constexpr reader with(const ending& separator) const
    {
      auto result = rest();
      result.m_endings = &separator;
      result.m_is_position = true;

      return result;
    }
    // ============

    // State
    //! Can a sequence end this reader?
    constexpr bool has_endings() const
    {
      return m_endings != nullptr;
    }

    //! Do reserved bytes stand before a sequence that may end this reader?
    constexpr bool has_reserved() const
    {
      for (const auto* ending = m_endings; ending; ending = ending->outer)
        if (ending->reserved < m_reserved)
          return true;

      return false;
    }

    //! The quote of the innermost enclosure around the position, or null.
    constexpr const size::active_quote* quote() const
    {
      return m_quote;
    }

    //! Does the content end here? Reserved bytes hide the sequence behind them, and an escape the closing marker in it.
    constexpr std::expected<bool, err::id> ends() const
    {
      if (is_finished())
        return true;

      if (m_quote)
        if (const auto escaped = escaped_width(*this, *m_quote); !escaped || *escaped > 0)
          return escaped.transform([](std::size_t) { return false; });

      // A complete sequence decides, even if another is incomplete.
      std::expected<bool, err::id> result = false;
      for (const auto* ending = m_endings; ending; ending = ending->outer)
      {
        if (ending->reserved != m_reserved)
          continue;

        const auto found = stands(ending->sequence);
        if (found && *found)
          return true;

        if (!found)
          result = found;
      }

      return result;
    }

    //! Is this a whole position between separators, which may be omitted?
    constexpr bool is_position() const
    {
      return m_is_position;
    }
    // =====

    // Movement
    //! Takes everything before the nearest sequence that may end this reader and before the bytes reserved there, or before the known end.
    constexpr std::expected<byte_view, err::id> take_rest()
    {
      if (!has_endings())
        return take(m_end);

      // The sequence may stand behind the reserved bytes.
      auto probe = rest();
      probe.m_end += m_reserved;

      for (;;)
      {
        const auto escaped = m_quote ? escaped_width(probe, *m_quote) : 0;
        if (!escaped)
          return std::unexpected(escaped.error());

        if (*escaped > 0)
        {
          probe.advance(m_quote->escape.size() + *escaped);
          continue;
        }

        const auto found = probe.find_ending();
        if (!found)
          return std::unexpected(found.error());

        if (*found)
        {
          const auto reserved = m_reserved - (*found)->reserved;
          if (probe.position() < reserved)
            return std::unexpected(m_overflow);

          return take(probe.position() - reserved);
        }

        if (probe.is_finished())
          return take(m_end);

        if (probe.available().empty())
          return std::unexpected(err::id::frame_not_ready);

        probe.advance(1);
      }
    }
    // ========

  private:
    std::size_t               m_reserved    = 0;       // Bytes behind this element that belong to its successors.
    const ending*             m_endings     = nullptr;
    const size::active_quote* m_quote       = nullptr;
    bool                      m_is_position = false;

  private:
    //! Returns the ending that stands here, or null. Of several, the outermost one wins. The end of this reader counts the reserved bytes.
    constexpr std::expected<const ending*, err::id> find_ending() const
    {
      std::expected<const ending*, err::id> result = nullptr;
      for (const auto* ending = m_endings; ending; ending = ending->outer)
      {
        // The bytes behind a separator that others have reserved must still have room.
        if (ending->sequence.size() + ending->reserved > m_end)
          continue;

        const auto found = stands(ending->sequence);
        if (found && *found)
          result = ending;

        // An incomplete sequence only matters if it leaves the element other bytes than the complete one so far.
        if (!found && !(result && *result && (*result)->reserved == ending->reserved))
          result = std::unexpected(found.error());
      }

      return result;
    }
  };
}
