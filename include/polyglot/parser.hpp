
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
#include <variant>
#include <tuple>

#include "error.hpp"

#include "schema/fields/containers.hpp"
#include "schema/fields/contents.hpp"
#include "schema/fields/elements.hpp"
#include "schema/fields/framing.hpp"
#include "schema/check/structure.hpp"
#include "schema/traits/position.hpp"
#include "schema/traits/field.hpp"
#include "schema/traits/boundary.hpp"
#include "schema/frame_data.hpp"

#include "parser/match.hpp"
#include "parser/region.hpp"
#include "parser/process.hpp"


namespace polyglot
{
  namespace detail
  {
    // Does the callback accept every message that the frame can carry?
    template<typename Callback, typename Frame, typename Contents>
    inline constexpr bool accepts_contents = false;

    template<typename Callback, typename Frame, typename... Messages>
    inline constexpr bool accepts_contents<Callback, Frame, Contents<Messages...>> = (std::is_invocable_r_v<void, Callback&, const FrameData<Frame, Messages>&> && ...);
  }

  template<typename Frame, typename Callback>
  class Parser
  {
  public:
    using ByteView = std::span<const std::uint8_t>;

  private:
    using Fields = decltype(std::declval<Frame>().fields);

    static constexpr std::size_t FieldCount    = std::tuple_size_v<Fields>;
    static constexpr std::size_t ContentsIndex = traits::position_contents<Frame>;
    static constexpr bool        HasContents   = ContentsIndex != traits::npos;

    static consteval void check_callback()
    {
      if constexpr (HasContents)
        static_assert(detail::accepts_contents<Callback, Frame, std::tuple_element_t<ContentsIndex, Fields>>, "Parser: callback must accept every message: void(const polyglot::FrameData<Frame, Content>&)");
      else
        static_assert(std::is_invocable_r_v<void, Callback&, const FrameData<Frame>&>, "Parser: expected callback signature: void(const polyglot::FrameData<Frame>&)");
    }

  public:
    explicit Parser(Frame frame, Callback callback)
      : m_frame{std::move(frame)}
      , m_data{m_frame}
      , m_callback{std::move(callback)}
      , m_offsets{}
    {
      check::validate_structure(std::type_identity<Frame>{});
      check_callback();
    }

    Parser(const Parser&) = delete;
    Parser& operator=(const Parser&) = delete;

    Parser(Parser&&) = delete;
    Parser& operator=(Parser&&) = delete;

    // One call parses the frame from its first byte; repeating an accumulated prefix repeats the same progress.
    std::expected<std::size_t, err::ID> process(ByteView data)
    {
      std::optional<err::ID> error;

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

      deliver();

      return m_offsets[FieldCount];
    }

  private:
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
    // The bytes the field at this offset may use. The schema selects the Length or marker that ends them, if any.
    template<traits::Boundary boundary>
    std::expected<detail::Region, err::ID> region(ByteView data, std::size_t offset) const
    {
      const auto arrived = data.subspan(offset);

      if constexpr (boundary.end_field == traits::npos)
        return detail::Region{arrived};
      else
      {
        const auto& source = std::get<boundary.end_field>(m_frame.fields);

        std::size_t end = 0;

        if constexpr (boundary.end_field == traits::position_length<Frame>)
        {
          // The fields already parsed inside the declared range took a part of it, and its end must be a possible offset.
          const auto used = offset - m_offsets[source.from];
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

    template<traits::Boundary boundary, typename Field>
    std::expected<std::size_t, err::ID> process_region(ByteView data, std::size_t offset, Field& field)
    {
      auto found = region<boundary>(data, offset);
      if (!found)
        return std::unexpected(found.error());

      return detail::process(*found, field);
    }

    template<std::size_t Index>
    std::expected<std::size_t, err::ID> process_field(ByteView data)
    {
      auto& field = std::get<Index>(m_frame.fields);

      if constexpr (Index == ContentsIndex)
        return process_contents(data, field);
      else
        return process_region<traits::boundary<Index, Frame>>(data, m_offsets[Index], field);
    }

    // The header selects one message, and only that message is parsed.
    template<typename... Messages>
    std::expected<std::size_t, err::ID> process_contents(ByteView data, Contents<Messages...>& contents)
    {
      std::expected<std::size_t, err::ID> result = std::unexpected(err::ID::ContentUnknown);

      auto select = [&]<typename Message>() -> bool
      {
        if (!detail::selects(typename Message::MatchPolicyT{}, m_frame))
          return false;

        result = process_message(data, contents.active.template emplace<Message>());

        return true;
      };

      (void)(select.template operator()<Messages>() || ...);

      return result;
    }

    template<typename MatchPolicy, typename... Members>
    std::expected<std::size_t, err::ID> process_message(ByteView data, Content<MatchPolicy, Members...>& message)
    {
      std::expected<std::size_t, err::ID> consumed = 0;

      auto parse = [&]<std::size_t Index>() -> bool
      {
        auto field = process_region<traits::message_boundary<Index, Content<MatchPolicy, Members...>, Frame>>(data, m_offsets[ContentsIndex] + *consumed, std::get<Index>(message.fields));

        if (field)
          *consumed += *field;
        else
          consumed = std::unexpected(field.error());

        return field.has_value();
      };

      [&]<std::size_t... I>(std::index_sequence<I...>) { (void)(parse.template operator()<I>() && ...); }(std::index_sequence_for<Members...>{});

      return consumed;
    }

    void deliver()
    {
      if constexpr (HasContents)
      {
        std::visit([&]<typename Message>(const Message& message)
        {
          const FrameData<Frame, Message> data{m_frame, message};
          std::invoke(m_callback, data);
        }, std::get<ContentsIndex>(m_frame.fields).active);
      }
      else
        std::invoke(m_callback, std::as_const(m_data));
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
