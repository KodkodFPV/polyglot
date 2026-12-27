#pragma once

#include <cstdint>
#include <cstddef>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/elements.hpp>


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
    // A frame that was started but not finished is incomplete: an exception has stopped it.
    void start()
    {
      m_position = 0;
      m_error.reset();
      m_is_finished = false;
    }

    void finish()
    {
      m_is_finished = true;
    }

    std::expected<std::span<const std::uint8_t>, err::id> frame() const
    {
      if (!m_is_finished)
        return std::unexpected(err::id::field_omitted);

      if (m_error)
        return std::unexpected(*m_error);

      return m_bytes.first(m_position);
    }
    // =====

    // State
    std::size_t position() const
    {
      return m_position;
    }

    // The bytes between two positions.
    std::span<const std::uint8_t> written(std::size_t from, std::size_t to) const
    {
      return m_bytes.subspan(from, to - from);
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
    std::span<std::uint8_t> m_bytes;
    std::size_t             m_position = 0;
    std::optional<err::id>  m_error;
    bool                    m_is_finished = false;
  };
}
