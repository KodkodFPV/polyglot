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
    inline constexpr bool accepts_contents<Callback, Frame, contents<Messages...>> = (std::is_invocable_r_v<void, Callback&, const frame_data<Frame, Messages>&> && ...);
  }

  template<typename Frame, typename Callback>
  class parser
  {
  public:
    using byte_view = std::span<const std::uint8_t>;

    explicit parser(Frame frame, Callback callback)
      : m_frame{std::move(frame)}
      , m_data{m_frame}
      , m_callback{std::move(callback)}
      , m_offsets{}
    {
      check::validate_structure(std::type_identity<Frame>{});
      check_callback();
    }

    parser(const parser&) = delete;
    parser& operator=(const parser&) = delete;

    parser(parser&&) = delete;
    parser& operator=(parser&&) = delete;

    // One call parses the frame from its first byte; repeating an accumulated prefix repeats the same progress.
    std::expected<std::size_t, err::id> process(byte_view data)
    {
      std::optional<err::id> error;

      auto parse = [&]<std::size_t Index>() -> bool
      {
        auto consumed = process_position<Index>(data);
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

      const bool parsed = [&]<std::size_t... I>(std::index_sequence<I...>) { return (parse.template operator()<I>() && ...); }(std::make_index_sequence<field_count>{});
      if (!parsed)
        return std::unexpected(*error);

      if constexpr (traits::position_checksum<Frame> != traits::npos)
      {
        if (error = validate_checksum(data); error)
          return std::unexpected(*error);
      }

      deliver();

      return m_offsets[field_count];
    }

  private:
    using fields_type = decltype(std::declval<Frame>().fields);

    static constexpr std::size_t field_count = std::tuple_size_v<fields_type>;

    static consteval void check_callback()
    {
      if constexpr (traits::position_contents<Frame> != traits::npos)
        static_assert(detail::accepts_contents<Callback, Frame, std::tuple_element_t<traits::position_contents<Frame>, fields_type>>, "parser: callback must accept every message: void(const polyglot::frame_data<Frame, Content>&)");
      else
        static_assert(std::is_invocable_r_v<void, Callback&, const frame_data<Frame>&>, "parser: expected callback signature: void(const polyglot::frame_data<Frame>&)");
    }

    // Is the declared range complete, with its length decoded, once the field at Index is parsed?
    template<std::size_t Index>
    static consteval bool completes_length()
    {
      constexpr auto position = traits::position_length<Frame>;

      if constexpr (position == traits::npos)
        return false;
      else
        return Index == std::max(position, std::tuple_element_t<position, fields_type>::to);
    }

  private:
    Frame             m_frame;
    frame_data<Frame> m_data;
    Callback          m_callback;

    std::array<std::size_t, field_count + 1> m_offsets;

  private:
    // The bytes the field at this offset may use. The schema selects the length or marker that ends them, if any.
    template<traits::boundary Boundary>
    std::expected<detail::region, err::id> find_region(byte_view data, std::size_t offset) const
    {
      const auto arrived = data.subspan(offset);

      if constexpr (Boundary.end_field == traits::npos)
        return detail::region{arrived};
      else
      {
        const auto& source = std::get<Boundary.end_field>(m_frame.fields);

        std::size_t end = 0;

        if constexpr (Boundary.end_field == traits::position_length<Frame>)
        {
          // The fields already parsed inside the declared range took a part of it, and its end must be a possible offset.
          const auto used = offset - m_offsets[source.from];
          if (used > *source.value || *source.value > std::numeric_limits<std::size_t>::max() - m_offsets[source.from])
            return std::unexpected(err::id::field_invalid_length);

          end = *source.value - used;
        }
        else
        {
          // A marker ends the region at its first complete occurrence.
          const auto found = std::ranges::search(arrived, source.sequence);
          if (found.empty())
            return std::unexpected(err::id::frame_not_ready);

          end = static_cast<std::size_t>(found.begin() - arrived.begin());
        }

        if (end < Boundary.reserved)
          return std::unexpected(err::id::field_invalid_length);

        // A field that crosses this end contradicts the declared or scanned frame extent.
        const auto size = end - Boundary.reserved;

        return detail::region{arrived.first(std::min(size, arrived.size())), size, err::id::field_invalid_length};
      }
    }

    template<traits::boundary Boundary, typename Field>
    std::expected<std::size_t, err::id> process_field(byte_view data, std::size_t offset, Field& field)
    {
      auto found = find_region<Boundary>(data, offset);
      if (!found)
        return std::unexpected(found.error());

      return detail::process(*found, field);
    }

    template<std::size_t Index>
    std::expected<std::size_t, err::id> process_position(byte_view data)
    {
      auto& field = std::get<Index>(m_frame.fields);

      if constexpr (Index == traits::position_contents<Frame>)
        return process_contents(data, field);
      else
        return process_field<traits::field_boundary<Index, Frame>>(data, m_offsets[Index], field);
    }

    // The header selects one message, and only that message is parsed.
    template<typename... Messages>
    std::expected<std::size_t, err::id> process_contents(byte_view data, contents<Messages...>& contents)
    {
      std::expected<std::size_t, err::id> result = std::unexpected(err::id::content_unknown);

      auto select = [&]<typename Message>() -> bool
      {
        if (!detail::selects(typename Message::match_policy_type{}, m_frame))
          return false;

        result = process_message(data, contents.active.template emplace<Message>());

        return true;
      };

      (void)(select.template operator()<Messages>() || ...);

      return result;
    }

    template<typename Message>
    std::expected<std::size_t, err::id> process_message(byte_view data, Message& message)
    {
      std::expected<std::size_t, err::id> consumed = 0;

      auto parse = [&]<std::size_t Index>() -> bool
      {
        auto field = process_field<traits::message_boundary<Index, Message, Frame>>(data, m_offsets[traits::position_contents<Frame>] + *consumed, std::get<Index>(message.fields));

        if (field)
          *consumed += *field;
        else
          consumed = std::unexpected(field.error());

        return field.has_value();
      };

      [&]<std::size_t... I>(std::index_sequence<I...>) { (void)(parse.template operator()<I>() && ...); }(std::make_index_sequence<std::tuple_size_v<decltype(message.fields)>>{});

      return consumed;
    }

    void deliver()
    {
      if constexpr (traits::position_contents<Frame> != traits::npos)
      {
        std::visit([&]<typename Message>(const Message& message)
        {
          const frame_data<Frame, Message> data{m_frame, message};
          std::invoke(m_callback, data);
        }, std::get<traits::position_contents<Frame>>(m_frame.fields).active);
      }
      else
        std::invoke(m_callback, std::as_const(m_data));
    }

    std::optional<err::id> validate_length() const
    {
      using length_type = std::tuple_element_t<traits::position_length<Frame>, fields_type>;

      const auto& length = std::get<traits::position_length<Frame>>(m_frame.fields);

      if (m_offsets[length_type::to + 1] - m_offsets[length_type::from] != *length.value)
        return err::id::field_invalid_length;

      return std::nullopt;
    }

    std::optional<err::id> validate_checksum(byte_view data) const
    {
      const auto& checksum = traits::get_checksum(m_frame);

      const auto from = m_offsets[checksum.from];
      const auto to = m_offsets[checksum.to + 1];

      if (checksum.calculate(data.subspan(from, to - from)) != *checksum.value)
        return err::id::checksum_invalid;

      return std::nullopt;
    }
  };
}
