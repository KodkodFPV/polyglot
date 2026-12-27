#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <array>
#include <span>
#include <expected>
#include <functional>
#include <tuple>

#include "error.hpp"

#include "schema/check/structure.hpp"
#include "schema/check/wire_size.hpp"
#include "schema/fields/containers.hpp"
#include "schema/fields/contents.hpp"
#include "schema/fields/elements.hpp"
#include "schema/fields/framing.hpp"
#include "schema/frame.hpp"
#include "schema/policy/match.hpp"
#include "schema/policy/split.hpp"
#include "schema/traits/identity.hpp"
#include "schema/traits/position.hpp"

#include "writer/container.hpp"
#include "writer/match.hpp"
#include "writer/output.hpp"


namespace polyglot
{
  // Gives the callback of a writer access to the frame, and to the message that it carries.
  template<typename Frame, typename Message = void>
  class frame_builder
  {
  public:
    explicit frame_builder(detail::output& output)
      : m_output{output}
    {

    }

    frame_builder(const frame_builder&) = delete;
    frame_builder& operator=(const frame_builder&) = delete;

    // Writes the whole frame. The arguments give every field of the frame and of the message once, in any order: set<Id>(value).
    // The fields that select the message have their values already.
    template<typename... Given>
    void fill(Given&&... given)
    {
      detail::validate_given<Given...>(std::type_identity<Frame>{}, std::type_identity<Message>{});

      auto keys = detail::make_keys<Frame>(match_policy_type{});
      static_assert((!detail::gives_key<std::remove_cvref_t<Given>, decltype(keys)> && ...), "writer: the message sets this field itself");

      m_output.start();

      offsets_type offsets{}; // Where every field starts, and where the last one ends.
      std::apply([&](auto&... key) { write_fields(offsets, given..., key...); }, keys);

      // The checksum may cover the length, so the length must be final before.
      if constexpr (constexpr auto position = traits::position_length<Frame>; position != traits::npos)
      {
        using length_type = std::tuple_element_t<position, fields_type>;

        m_output.patch(offsets[position], [&](std::span<std::uint8_t> room) { return length_type::encode(offsets[length_type::to + 1] - offsets[length_type::from], room); });
      }

      if constexpr (constexpr auto position = traits::position_checksum<Frame>; position != traits::npos)
      {
        using checksum_type = std::tuple_element_t<position, fields_type>;

        m_output.patch(offsets[position], [&](std::span<std::uint8_t> room) { return checksum_type::encode(checksum_type::calculate(m_output.written(offsets[checksum_type::from], offsets[checksum_type::to + 1])), room); });
      }

      m_output.finish();
    }

  private:
    using fields_type = typename Frame::fields_type;

    using match_policy_type = typename std::conditional_t<std::is_void_v<Message>, content<match::always>, Message>::match_policy_type;

    static constexpr std::size_t field_count = std::tuple_size_v<fields_type>;

    using offsets_type = std::array<std::size_t, field_count + 1>;

  private:
    detail::output& m_output;

  private:
    template<typename... Given>
    void write_fields(offsets_type& offsets, Given&... given)
    {
      [&]<std::size_t... I>(std::index_sequence<I...>) { ((write_field<std::tuple_element_t<I, fields_type>>(given...), offsets[I + 1] = m_output.position()), ...); }(std::make_index_sequence<field_count>{});
    }

    template<typename Field, typename... Given>
    void write_field(Given&... given)
    {
      if constexpr (traits::is_contents<Field>)
        detail::write_message(m_output, Message{}, given...);
      else if constexpr (traits::is_field<Field>)
        detail::write_field<check::unbounded>(m_output, split::implicit{}, Field{}, given...);
      else if constexpr (traits::is_length<Field> || traits::is_checksum<Field>)
        m_output.skip(Field::size_policy_type::size);
      else
        m_output.write([](std::span<std::uint8_t> room) { return Field::encode(room); });
    }
  };

  template<typename Frame, typename Callback>
  class writer
  {
  public:
    explicit writer(Frame, Callback callback)
      : m_callback{std::move(callback)}
    {
      check::validate_structure(std::type_identity<Frame>{});
    }

    // One call writes one frame at the start of the output and returns its bytes.
    // Message names the content to write, one of those that the frame lists.
    template<typename Message = void>
    std::expected<std::span<const std::uint8_t>, err::id> process(std::span<std::uint8_t> output)
    {
      static_assert(detail::carries_message<Frame, Message>(), "writer: process must name a message of the frame, and none without contents: process<Message>(output)");

      using builder_type = frame_builder<Frame, Message>;
      static_assert(std::is_invocable_v<Callback&, builder_type&>, "writer: callback must accept the frame_builder: void(polyglot::frame_builder<Frame>&), or void(polyglot::frame_builder<Frame, Message>&)");

      detail::output result{output};
      builder_type data{result};
      static_cast<void>(std::invoke(m_callback, data));

      return result.frame();
    }

  private:
    Callback m_callback;
  };
}
