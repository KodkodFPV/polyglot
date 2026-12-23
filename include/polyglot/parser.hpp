
#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <ranges>
#include <array>
#include <span>
#include <optional>
#include <expected>
#include <functional>
#include <tuple>

#include "error.hpp"

#include "schema/fields/containers.hpp"
#include "schema/fields/elements.hpp"
#include "schema/fields/framing.hpp"
#include "schema/check/structure.hpp"
#include "schema/traits/position.hpp"
#include "schema/traits/field.hpp"
#include "schema/traits/boundary.hpp"
#include "schema/frame_data.hpp"

#include "parser/region.hpp"
#include "parser/process.hpp"


namespace polyglot
{
  template<typename Frame, typename Callback>
  class Parser
  {
  public:
    using ByteView = std::span<const std::uint8_t>;

    static_assert(std::is_invocable_r_v<void, Callback&, const FrameData<Frame>&>, "Parser: expected callback signature: void(const polyglot::FrameData<Frame>&)");

  public:
    explicit Parser(Frame frame, Callback callback)
      : m_frame{std::move(frame)}
      , m_data{m_frame}
      , m_callback{std::move(callback)}
      , m_offsets{}
    {
      check::validate_structure(std::type_identity<Frame>{});
    }

    Parser(const Parser&) = delete;
    Parser& operator=(const Parser&) = delete;

    Parser(Parser&&) = delete;
    Parser& operator=(Parser&&) = delete;

    // One call parses the frame from its first byte; repeating an accumulated prefix repeats the same progress.
    std::expected<std::size_t, err::ID> process(ByteView data)
    {
      std::optional<err::ID> error;

      m_offsets[0] = 0;

      auto parse = [&]<std::size_t Index>() -> bool
      {
        auto consumed = process_field<Index>(data);
        if (!consumed)
        {
          error = consumed.error();
          return false;
        }

        m_offsets[Index + 1] = m_offsets[Index] + *consumed;

        if constexpr (completes_length<Index>())
        {
          if (error = validate_length(); error)
            return false;
        }

        return true;
      };

      const bool parsed = [&]<std::size_t... I>(std::index_sequence<I...>) { return (parse.template operator()<I>() && ...); }(std::make_index_sequence<FieldCount>{});
      if (!parsed)
        return std::unexpected(*error);

      if constexpr (traits::position_checksum<Frame> != traits::npos)
      {
        if (error = validate_checksum(data); error)
          return std::unexpected(*error);
      }

      std::invoke(m_callback, std::as_const(m_data));

      return m_offsets[FieldCount];
    }

  private:
    using Fields = decltype(std::declval<Frame>().fields);

    static constexpr std::size_t FieldCount = std::tuple_size_v<Fields>;

    // Is the declared range complete, with its Length decoded, once the field at Index is parsed?
    template<std::size_t Index>
    static consteval bool completes_length()
    {
      constexpr auto position = traits::position_length<Frame>;

      if constexpr (position == traits::npos)
        return false;
      else
        return Index == std::max(position, std::tuple_element_t<position, Fields>::to);
    }

  private:
    Frame            m_frame;
    FrameData<Frame> m_data;
    Callback         m_callback;

    std::array<std::size_t, FieldCount + 1> m_offsets;

  private:
    // The bytes the field at Index may use. The schema selects the Length or marker that ends them, if any.
    template<std::size_t Index>
    std::expected<detail::Region, err::ID> region(ByteView data) const
    {
      constexpr auto boundary = traits::boundary<Index, Frame>;

      const auto arrived = data.subspan(m_offsets[Index]);

      if constexpr (boundary.end_field == traits::npos)
        return detail::Region{arrived};
      else
      {
        const auto& source = std::get<boundary.end_field>(m_frame.fields);

        std::size_t end = 0;

        if constexpr (boundary.end_field == traits::position_length<Frame>)
        {
          // The fields already parsed inside the declared range took a part of it, and its end must be a possible offset.
          const auto used = m_offsets[Index] - m_offsets[source.from];
          if (*source.value < used || *source.value > std::numeric_limits<std::size_t>::max() - m_offsets[source.from])
            return std::unexpected(err::ID::FieldInvalidLength);

          end = *source.value - used;
        }
        else
        {
          // A marker ends the region at its first complete occurrence.
          const auto found = std::ranges::search(arrived, source.sequence);
          if (found.empty())
            return std::unexpected(err::ID::FrameNotReady);

          end = static_cast<std::size_t>(found.begin() - arrived.begin());
        }

        if (end < boundary.reserved)
          return std::unexpected(err::ID::FieldInvalidLength);

        // A field that crosses this end contradicts the declared or scanned frame extent.
        const auto size = end - boundary.reserved;

        return detail::Region{arrived.first(std::min(size, arrived.size())), size, err::ID::FieldInvalidLength};
      }
    }

    template<std::size_t Index>
    std::expected<std::size_t, err::ID> process_field(ByteView data)
    {
      auto found = region<Index>(data);
      if (!found)
        return std::unexpected(found.error());

      return detail::process(*found, std::get<Index>(m_frame.fields));
    }

    std::optional<err::ID> validate_length() const
    {
      using Length = std::tuple_element_t<traits::position_length<Frame>, Fields>;

      const auto& length = std::get<traits::position_length<Frame>>(m_frame.fields);

      if (m_offsets[Length::to + 1] - m_offsets[Length::from] != *length.value)
        return err::ID::FieldInvalidLength;

      return std::nullopt;
    }

    std::optional<err::ID> validate_checksum(ByteView data) const
    {
      const auto& checksum = traits::field_checksum(m_frame);

      const auto from = m_offsets[checksum.from];
      const auto to = m_offsets[checksum.to + 1];

      if (checksum.calculate(data.subspan(from, to - from)) != *checksum.value)
        return err::ID::ChecksumInvalid;

      return std::nullopt;
    }
  };
}
