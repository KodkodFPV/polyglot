/**
 * @file
 *
 * Refers to the memory that a frame is written to, and holds the first error.
 *
 * A frame is written in one pass. Only two things change bytes in front of the position that is reached:
 *
 * - The bytes that depend on later ones, such as a length or a size prefix: skip() leaves room for them, and patch() fills it.
 * - The escapes of a text: escape() moves the written text apart to put them in.
 */

#pragma once

#include <cstdint>
#include <cstddef>
#include <utility>
#include <algorithm>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/decoder/cursor.hpp>

#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/policy/size.hpp>


namespace polyglot::detail
{
  //! Writes one frame from its first byte to its last one.
  //! It remembers the first error, because the functions of the application return none, and writes nothing after it.
  class output
  {
  public:
    //! Writes at the start of these bytes.
    explicit output(std::span<std::uint8_t> bytes)
      : m_bytes{bytes}
    {

    }

    // State
    //! The bytes of the finished frame, or the first error.
    std::expected<std::span<const std::uint8_t>, err::id> frame() const
    {
      if (m_error)
        return std::unexpected(*m_error);

      return m_bytes.first(m_position);
    }

    //! The number of bytes that are written.
    std::size_t position() const
    {
      return m_position;
    }

    //! The bytes between two positions.
    std::span<std::uint8_t> written(std::size_t from, std::size_t to) const
    {
      return m_bytes.subspan(from, to - from);
    }

    //! Do the innermost open quotes have an escape?
    bool has_escape() const
    {
      return m_quote && !m_quote->escape.empty();
    }

    //! The quotes of the innermost open enclosure, or null. Returns those that were set before.
    const size::active_quote* set_quote(const size::active_quote* quote)
    {
      return std::exchange(m_quote, quote);
    }

    //! Keeps the error, unless there is an earlier one.
    void fail(err::id error)
    {
      if (!m_error)
        m_error = error;
    }
    // =====

    // Movement
    //! Encode gets the free bytes, writes at their start, and returns how many it took.
    template<typename Encode>
    void write(Encode encode)
    {
      if (m_error)
        return;

      const std::expected<std::size_t, err::id> size = encode(m_bytes.subspan(m_position));
      if (size)
        m_position += *size;
      else
        fail(size.error());
    }

    //! Copies the bytes behind those that are written.
    void copy(std::span<const std::uint8_t> bytes)
    {
      write([&](std::span<std::uint8_t> room) { return copy_bytes(bytes, room); });
    }

    //! Leaves room for bytes that depend on later ones.
    void skip(std::size_t count)
    {
      write([&](std::span<std::uint8_t> room) -> std::expected<std::size_t, err::id>
      {
        if (count > room.size())
          return std::unexpected(err::id::codec_value_out_of_range);

        return count;
      });
    }

    //! Fills what was written from this position on with zeros up to the size.
    void fill(std::size_t start, std::size_t size)
    {
      write([&](std::span<std::uint8_t> room) -> std::expected<std::size_t, err::id>
      {
        const auto used = m_position - start;
        if (used > size || size - used > room.size())
          return std::unexpected(err::id::codec_value_out_of_range);

        std::ranges::fill(room.first(size - used), std::uint8_t{0});

        return size - used;
      });
    }

    //! Puts an escape before every escape and closing marker of the text behind start.
    void escape(std::size_t start)
    {
      // Returns the width of the sequence here that needs an escape, or zero. The whole text has been written, so the answer is known.
      auto measure = [&](const cursor& text) -> std::size_t
      {
        for (const auto sequence : m_quote->escapable())
          if (text.stands(sequence).value_or(false))
            return sequence.size();

        return 0;
      };

      const auto size = m_position - start;

      std::size_t count = 0;
      for (cursor text{written(start, m_position), size}; !text.is_finished();)
      {
        const auto width = measure(text);
        count += width > 0;
        text.advance(std::max<std::size_t>(width, 1));
      }

      skip(count * m_quote->escape.size());

      const auto bytes = written(start, m_position);
      if (bytes.size() == size) // Nothing to escape, or no room for it.
        return;

      // The text moves to the end of its room and is copied back from there. The target reaches the source only behind the last escape.
      std::ranges::copy_backward(bytes.first(size), bytes.end());

      auto target = bytes.begin();
      for (cursor text{bytes.last(size), size}; !text.is_finished();)
      {
        const auto width = measure(text);
        if (width > 0)
          target = std::ranges::copy(m_quote->escape, target).out;

        // One by one, because the target may be the source.
        for (const auto byte : *text.take(std::max<std::size_t>(width, 1)))
          *target++ = byte;
      }
    }

    //! Fills the room that was left at an earlier position.
    template<typename Encode>
    void patch(std::size_t position, Encode encode)
    {
      if (m_error)
        return;

      if (const std::expected<std::size_t, err::id> size = encode(m_bytes.subspan(position)); !size)
        fail(size.error());
    }
    // ========

  private:
    std::optional<err::id>    m_error;
    std::span<std::uint8_t>   m_bytes;
    std::size_t               m_position = 0;
    const size::active_quote* m_quote = nullptr;
  };
}
