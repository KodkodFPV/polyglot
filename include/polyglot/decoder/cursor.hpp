#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <algorithm>
#include <array>
#include <span>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::detail
{
  //! Moves through the bytes of an input up to its permitted end, and tells which sequences stand at its position.
  //! An answer is frame_not_ready as long as more input could change it.
  class cursor
  {
  public:
    using byte_view = std::span<const std::uint8_t>;

    //! So far away that no movement brings it within reach.
    static constexpr std::size_t unbounded = std::numeric_limits<std::size_t>::max();

    //! The input may reach beyond the end. Overflow is reported when an element cannot fit that end.
    constexpr explicit cursor(byte_view input, std::size_t end = unbounded, err::id overflow = err::id::field_invalid_size)
      : m_input{input}
      , m_end{end}
      , m_overflow{overflow}
    {

    }

    //! Changes the error for an element that does not fit the end.
    constexpr void set_overflow(err::id overflow)
    {
      m_overflow = overflow;
    }

    // State
    //! The number of bytes between the start of this cursor and its position.
    constexpr std::size_t position() const
    {
      return m_position;
    }

    //! Is the end reached?
    constexpr bool is_finished() const
    {
      return m_end == 0;
    }

    //! The arrived bytes before the end.
    constexpr byte_view available() const
    {
      return m_input.first(std::min(m_end, m_input.size()));
    }
    // =====

    // Movement
    //! Moves behind this number of bytes, which must have arrived.
    constexpr void advance(std::size_t count)
    {
      m_input = m_input.subspan(count);
      m_position += count;
      m_end -= count;
    }

    //! Returns the next bytes and moves behind them, or returns an error if they do not fit or have not arrived.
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
    // ========

    // Sequences at the position
    //! Do both sequences stand here, one after the other?
    constexpr std::expected<bool, err::id> stands(byte_view first, byte_view second = {}) const
    {
      if (first.size() + second.size() > m_end)
        return false;

      const auto bytes = available();
      for (std::size_t i = 0; i < first.size() + second.size(); ++i)
      {
        if (i == bytes.size())
          return std::unexpected(err::id::frame_not_ready);

        if (bytes[i] != (i < first.size() ? first[i] : second[i - first.size()]))
          return false;
      }

      return true;
    }

    //! Returns the entry with the longest sequence that stands here, or null.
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
    // =========================

  protected:
    byte_view   m_input;                // Arrived bytes from the position on. They may reach beyond the end.
    std::size_t m_position = 0;
    std::size_t m_end      = unbounded; // Permitted end, counted from the position.
    err::id     m_overflow = err::id::field_invalid_size;
  };
}
