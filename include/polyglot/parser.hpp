#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <array>
#include <span>
#include <optional>
#include <expected>
#include <functional>
#include <variant>
#include <tuple>

#include "error.hpp"
#include "frame_data.hpp"

#include "schema/fields/containers.hpp"
#include "schema/fields/contents.hpp"
#include "schema/fields/elements.hpp"
#include "schema/fields/framing.hpp"
#include "schema/check/structure.hpp"
#include "schema/traits/position.hpp"
#include "schema/traits/field.hpp"
#include "schema/traits/boundary.hpp"

#include "parser/container.hpp"
#include "parser/element.hpp"
#include "parser/match.hpp"
#include "parser/reader.hpp"
#include "parser/size.hpp"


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
    {
      check::validate_structure(std::type_identity<Frame>{});

      if constexpr (traits::position_contents<Frame> != traits::npos)
        static_assert(detail::accepts_contents<Callback, Frame, std::tuple_element_t<traits::position_contents<Frame>, fields_type>>, "parser: callback must accept every message: void(const polyglot::frame_data<Frame, Content>&)");
      else
        static_assert(std::is_invocable_r_v<void, Callback&, const frame_data<Frame>&>, "parser: expected callback signature: void(const polyglot::frame_data<Frame>&)");
    }

    parser(const parser&) = delete;
    parser& operator=(const parser&) = delete;

    parser(parser&&) = delete;
    parser& operator=(parser&&) = delete;

    // One call parses the frame from its first byte; repeating an accumulated prefix repeats the same progress.
    std::expected<std::size_t, err::id> process(byte_view data)
    {
      offsets_type offsets{}; // Where every field starts, and where the last one ends.
      std::optional<err::id> error;

      auto parse = [&]<std::size_t Index>() -> bool
      {
        auto& field = std::get<Index>(m_frame.fields);

        // The header selects one message, and only that message is parsed.
        if constexpr (Index == traits::position_contents<Frame>)
          if (!detail::select(field, m_frame))
          {
            error = err::id::content_unknown;
            return false;
          }

        auto input = make_reader<Index>(data, offsets);
        if (!input)
          error = input.error();
        else if constexpr (Index == traits::position_contents<Frame>)
          error = std::visit([&](auto& message) { return detail::parse_content(*input, message); }, field.active);
        else
        {
          // Clears the nested elements as well, so an omitted one does not keep an earlier result.
          detail::clear(field);
          error = detail::parse_element(*input, field.policy_size, field);
        }

        if (!error)
        {
          offsets[Index + 1] = offsets[Index] + input->position();
          error = validate<Index>(data, offsets);
        }

        return !error;
      };

      [&]<std::size_t... I>(std::index_sequence<I...>) { static_cast<void>((parse.template operator()<I>() && ...)); }(std::make_index_sequence<field_count>{});
      if (error)
        return std::unexpected(*error);

      deliver();

      return offsets[field_count];
    }

  private:
    using fields_type = decltype(std::declval<Frame>().fields);

    static constexpr std::size_t field_count = std::tuple_size_v<fields_type>;

    using offsets_type = std::array<std::size_t, field_count + 1>;

  private:
    Frame             m_frame;
    frame_data<Frame> m_data;
    Callback          m_callback;

  private:
    // Reads the bytes that the field at Index may use. The schema selects what ends them: the field itself, a length, or a marker.
    template<std::size_t Index>
    std::expected<detail::reader, err::id> make_reader(byte_view data, const offsets_type& offsets) const
    {
      constexpr auto boundary = traits::field_boundary<Index, Frame>;

      const auto input = data.subspan(offsets[Index]);

      if constexpr (boundary.end_field == traits::npos)
        return detail::reader{input};
      else
      {
        using end_type = std::tuple_element_t<boundary.end_field, fields_type>;

        if constexpr (boundary.end_field == traits::position_length<Frame>)
        {
          const auto size = *std::get<boundary.end_field>(m_frame.fields).value;
          const auto used = offsets[Index] - offsets[end_type::from];

          // The fields already parsed inside the declared range take a part of it, and its end must be a possible offset.
          if (used > size || size > std::numeric_limits<std::size_t>::max() - offsets[end_type::from])
            return std::unexpected(err::id::field_invalid_length);

          return detail::reader{input, size - used, err::id::field_invalid_length}.before(boundary.reserved);
        }
        else
        {
          static constexpr detail::ending marker{end_type::sequence};

          return detail::reader{input, detail::reader::unbounded, err::id::field_invalid_length}.until(marker).and_then([](const detail::reader& region) { return region.before(boundary.reserved); });
        }
      }
    }

    // Checks the length as soon as its range is complete, and the checksum after the last field.
    template<std::size_t Index>
    std::optional<err::id> validate(byte_view data, const offsets_type& offsets) const
    {
      if constexpr (constexpr auto position = traits::position_length<Frame>; position != traits::npos)
      {
        using length_type = std::tuple_element_t<position, fields_type>;

        if constexpr (Index == std::max(position, length_type::to))
          if (offsets[length_type::to + 1] - offsets[length_type::from] != *std::get<position>(m_frame.fields).value)
            return err::id::field_invalid_length;
      }

      if constexpr (traits::position_checksum<Frame> != traits::npos && Index + 1 == field_count)
      {
        const auto& checksum = traits::get_checksum(m_frame);

        if (checksum.calculate(data.subspan(offsets[checksum.from], offsets[checksum.to + 1] - offsets[checksum.from])) != *checksum.value)
          return err::id::checksum_invalid;
      }

      return std::nullopt;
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
  };
}
