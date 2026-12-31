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
#include "schema/traits/suffix_width.hpp"

#include "decoder/container.hpp"
#include "decoder/match.hpp"
#include "decoder/reader.hpp"
#include "decoder/size_policy.hpp"
#include "decoder/storage.hpp"


//! Parses and writes frames that a schema describes.
namespace polyglot
{
  //! @addtogroup calls
  //! @{

  namespace detail
  {
    //! Does the callback accept every message that the frame can carry?
    template<typename Callback, typename Frame, typename Contents>
    inline constexpr bool accepts_contents = false;

    //! The callback must take the frame_data of every message.
    template<typename Callback, typename Frame, typename... Messages>
    inline constexpr bool accepts_contents<Callback, Frame, contents<Messages...>> = (std::is_invocable_r_v<void, Callback&, const frame_data<Frame, Messages>&> && ...);
  }

  /**
   * Parses frames of one schema, and passes each valid one to a callback.
   *
   * It owns the storage for the parsed values and never allocates. It can be neither copied nor moved.
   *
   * `polyglot::decoder decoder{frame{}, [](const polyglot::frame_data<frame>& data) { use(data.get<1>()); }};`
   *
   * @tparam Frame     The schema, a polyglot::frame. An invalid one does not compile.
   * @tparam Callback  Accepts `const frame_data<Frame>&`, or `const frame_data<Frame, Content>&` for each of the contents of the frame.
   */
  template<typename Frame, typename Callback>
  class decoder
  {
  public:
    //! Bytes of the application, which the decoder only reads.
    using byte_view = std::span<const std::uint8_t>;

    /**
     * Takes the schema from the type of the first argument, and stores the callback.
     *
     * @param callback  Runs once for each valid frame. Its result is ignored. It must not call process() of the same decoder.
     */
    explicit decoder(Frame, Callback callback)
      : m_data{m_storage}
      , m_callback{std::move(callback)}
    {
      check::validate_structure(std::type_identity<Frame>{});

      if constexpr (traits::position_contents<Frame> != traits::npos)
        static_assert(detail::accepts_contents<Callback, Frame, std::tuple_element_t<traits::position_contents<Frame>, fields_type>>, "decoder: callback must accept every message: void(const polyglot::frame_data<Frame, Content>&)");
      else
        static_assert(std::is_invocable_r_v<void, Callback&, const frame_data<Frame>&>, "decoder: expected callback signature: void(const polyglot::frame_data<Frame>&)");
    }

    decoder(const decoder&) = delete;
    decoder& operator=(const decoder&) = delete;

    decoder(decoder&&) = delete;
    decoder& operator=(decoder&&) = delete;

    /**
     * Parses one frame from the first byte of the data, and calls the callback once if the frame is valid.
     *
     * Nothing is kept for the next call. An incomplete frame is parsed again from its first byte.
     *
     * @param data  The received bytes, starting with the frame. More bytes may follow. The callback gets spans into them.
     *
     * @return The number of bytes of the frame. The next frame starts behind them.
     * @retval err::decoder::frame_not_ready  The frame is incomplete. Call again with the same bytes and the new ones behind them.
     * @retval err::decoder, err::field, err::codec  Any other error, also one of an own codec: the frame is invalid, and the callback has not run.
     */
    std::expected<std::size_t, error> process(byte_view data)
    {
      offsets_type offsets{}; // Where every field starts, and where the last one ends.
      std::optional<error> result;

      auto parse = [&]<std::size_t Index>() -> bool
      {
        auto& member = std::get<Index>(m_storage.members);

        // The header selects one message, and only that message is parsed.
        if constexpr (Index == traits::position_contents<Frame>)
          if (!detail::select(member, m_storage))
          {
            result = err::decoder::unknown_content;
            return false;
          }

        auto input = make_reader<Index>(data, offsets);
        if (!input)
          result = input.error();
        else if constexpr (Index == traits::position_contents<Frame>)
          result = std::visit([&](auto& message) { return detail::parse_content(*input, message); }, member.active);
        else
        {
          // Clears the nested elements as well, so an omitted one does not keep an earlier result.
          detail::clear(member);
          result = detail::parse_element(*input, typename std::tuple_element_t<Index, fields_type>::size_policy_type{}, member);
        }

        if (!result)
        {
          offsets[Index + 1] = offsets[Index] + input->position();
          result = validate<Index>(data, offsets);
        }

        return !result;
      };

      [&]<std::size_t... I>(std::index_sequence<I...>) { static_cast<void>((parse.template operator()<I>() && ...)); }(std::make_index_sequence<field_count>{});
      if (result)
        return std::unexpected(*result);

      deliver();

      return offsets[field_count];
    }

  private:
    using fields_type = typename Frame::fields_type;

    static constexpr std::size_t field_count = std::tuple_size_v<fields_type>;

    using offsets_type = std::array<std::size_t, field_count + 1>;

  private:
    detail::storage<Frame> m_storage;
    frame_data<Frame>      m_data;
    Callback               m_callback;

  private:
    //! Returns a reader for the bytes that the field at Index may use. The schema selects what ends them: the field itself, a length, or a marker.
    template<std::size_t Index>
    std::expected<detail::reader, error> make_reader(byte_view data, const offsets_type& offsets) const
    {
      constexpr auto suffix = *traits::suffix_width<Index, Frame>;

      const auto input = data.subspan(offsets[Index]);

      if constexpr (traits::is_covered<Index, Frame>)
      {
        constexpr auto position = traits::position_length<Frame>;
        constexpr auto from = std::tuple_element_t<position, fields_type>::from;

        const auto size = *std::get<position>(m_storage.members).value;
        const auto used = offsets[Index] - offsets[from];

        // The fields already parsed inside the declared range take a part of it, and its end must be a possible offset.
        if (used > size || size > std::numeric_limits<std::size_t>::max() - offsets[from])
          return std::unexpected(err::field::invalid_length);

        return detail::reader{input, size - used, err::field::invalid_length}.before(suffix);
      }
      else if constexpr (traits::is_open<std::tuple_element_t<Index, fields_type>>)
      {
        static constexpr detail::ending marker{std::tuple_element_t<traits::position_marker<Frame>, fields_type>::sequence};

        return detail::reader{input, detail::reader::unbounded, err::field::invalid_length}.until(marker).and_then([](const detail::reader& region) { return region.before(suffix); });
      }
      else
        return detail::reader{input};
    }

    //! Checks the length as soon as its range is complete, and the checksum after the last field.
    template<std::size_t Index>
    std::optional<error> validate(byte_view data, const offsets_type& offsets) const
    {
      if constexpr (constexpr auto position = traits::position_length<Frame>; position != traits::npos)
      {
        using length_type = std::tuple_element_t<position, fields_type>;

        if constexpr (Index == std::max(position, length_type::to))
          if (offsets[length_type::to + 1] - offsets[length_type::from] != *std::get<position>(m_storage.members).value)
            return err::field::invalid_length;
      }

      if constexpr (constexpr auto position = traits::position_checksum<Frame>; position != traits::npos && Index + 1 == field_count)
      {
        using checksum_type = std::tuple_element_t<position, fields_type>;

        if (checksum_type::calculate(data.subspan(offsets[checksum_type::from], offsets[checksum_type::to + 1] - offsets[checksum_type::from])) != *std::get<position>(m_storage.members).value)
          return err::field::invalid_checksum;
      }

      return std::nullopt;
    }

    //! Calls the callback with the frame, and with the message that it carries.
    void deliver()
    {
      if constexpr (traits::position_contents<Frame> != traits::npos)
      {
        std::visit([&]<typename Message>(const detail::storage<Message>& message)
        {
          const frame_data<Frame, Message> data{m_storage, message};
          std::invoke(m_callback, data);
        }, std::get<traits::position_contents<Frame>>(m_storage.members).active);
      }
      else
        std::invoke(m_callback, std::as_const(m_data));
    }
  };

  //! @}
}
