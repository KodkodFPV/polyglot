#pragma once

#include <cstdint>
#include <cstddef>
#include <utility>
#include <algorithm>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/policy/size.hpp>


namespace polyglot::detail
{
  // Writes one frame from its first byte to its last one.
  // It remembers the first error, because the functions of the application return none, and writes nothing after it.
  class output
  {
  public:
    explicit output(std::span<std::uint8_t> bytes)
      : m_bytes{bytes}
    {

    }

    // Frame
    // The frame and each appended element are started and finished. An exception leaves them open, even if the application catches it.
    void start_frame()
    {
      m_position = 0;
      m_error.reset();
      m_quote = nullptr;
      m_open = 1;
    }

    void start_element()
    {
      ++m_open;
    }

    void finish()
    {
      --m_open;
    }

    std::expected<std::span<const std::uint8_t>, err::id> frame() const
    {
      if (m_error)
        return std::unexpected(*m_error);

      if (m_open != 0)
        return std::unexpected(err::id::field_omitted);

      return m_bytes.first(m_position);
    }
    // =====

    // State
    std::size_t position() const
    {
      return m_position;
    }

    // The bytes between two positions.
    std::span<std::uint8_t> written(std::size_t from, std::size_t to) const
    {
      return m_bytes.subspan(from, to - from);
    }

    // The quotes of the innermost open enclosure, or null.
    const size::active_quote* quote() const
    {
      return m_quote;
    }

    // Returns the quotes that were set before.
    const size::active_quote* set_quote(const size::active_quote* quote)
    {
      return std::exchange(m_quote, quote);
    }

    void fail(err::id error)
    {
      if (!m_error)
        m_error = error;
    }
    // =====

    // Movement
    // Encode gets the free bytes, writes at their start, and returns how many it took.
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

    void copy(std::span<const std::uint8_t> bytes)
    {
      write([&](std::span<std::uint8_t> room) { return copy_bytes(bytes, room); });
    }

    // Leaves room for bytes that depend on later ones.
    void skip(std::size_t count)
    {
      write([&](std::span<std::uint8_t> room) -> std::expected<std::size_t, err::id>
      {
        if (count > room.size())
          return std::unexpected(err::id::codec_value_out_of_range);

        return count;
      });
    }

    // Fills what was written from this position on with zeros up to the size.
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

    // Fills the room that was left at an earlier position.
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
    std::span<std::uint8_t>   m_bytes;
    std::size_t               m_position = 0;
    std::optional<err::id>    m_error;
    const size::active_quote* m_quote = nullptr;
    std::size_t               m_open = 1; // Parts of the frame that are not finished. Before the first call of fill, this is the frame itself.
  };
}
