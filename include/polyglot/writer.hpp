#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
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
#include "writer/given.hpp"
#include "writer/output.hpp"


namespace polyglot
{
  namespace detail
  {
    // Can the frame carry this message? Without contents, it has none, and the message is void.
    template<typename Contents, typename Message>
    inline constexpr bool has_message = false;

    template<typename... Messages, typename Message>
    inline constexpr bool has_message<contents<Messages...>, Message> = (std::same_as<Messages, Message> || ...);

    template<typename Frame, typename Message>
    consteval bool carries_message()
    {
      if constexpr (constexpr auto position = traits::position_contents<Frame>; position != traits::npos)
        return has_message<std::tuple_element_t<position, typename Frame::fields_type>, Message>;
      else
        return std::is_void_v<Message>;
    }

    // Each find_condition() overload returns the condition of a match policy on the field with this ID, or match::always if there is none.
    template<auto Id>
    consteval match::always find_condition(const match::always&)
    {
      return {};
    }

    template<auto Id, typename... Conditions>
    consteval auto find_condition(const match::all<Conditions...>&)
    {
      if constexpr (constexpr auto position = traits::find_position(std::array{traits::detail::is_same_id<Id, Conditions::id>()...}); position != traits::npos)
        return std::tuple_element_t<position, std::tuple<Conditions...>>{};
      else
        return match::always{};
    }

    template<auto Id, auto Key, auto Value>
    consteval auto find_condition(const match::equals<Key, Value>&)
    {
      return find_condition<Id>(match::all<match::equals<Key, Value>>{});
    }
  }

  // Gives the callback of a writer access to the frame, and to the message that it carries.
  template<typename Frame, typename Message = void>
  class frame_builder
  {
  public:
    using result_type = std::expected<std::span<const std::uint8_t>, err::id>;

    frame_builder(std::span<std::uint8_t> bytes, result_type& result)
      : m_bytes{bytes}
      , m_result{result}
    {

    }

    frame_builder(const frame_builder&) = delete;
    frame_builder& operator=(const frame_builder&) = delete;

    // Writes the whole frame. The arguments give every field of the frame and of the message once, in any order: set<Id>(value).
    // The message sets the fields that select it. If one of them must stand in quotes, set<Id, Quote>() names them.
    template<typename... Given>
    void fill(Given&&... given)
    {
      detail::validate_given<Given...>(std::type_identity<Frame>{}, std::type_identity<Message>{});

      // This stays the result if an exception stops the call.
      m_result = std::unexpected(err::id::field_omitted);

      detail::output output{m_bytes};

      std::array<std::size_t, field_count + 1> offsets{}; // Where every field starts, and where the last one ends.
      [&]<std::size_t... I>(std::index_sequence<I...>) { ((write_field<std::tuple_element_t<I, fields_type>>(output, given...), offsets[I + 1] = output.position()), ...); }(std::make_index_sequence<field_count>{});

      // The checksum may cover the length, so the length comes first.
      if constexpr (constexpr auto position = traits::position_length<Frame>; position != traits::npos)
      {
        using length_type = std::tuple_element_t<position, fields_type>;

        output.patch(offsets[position], [&](std::span<std::uint8_t> room) { return length_type::encode(offsets[length_type::to + 1] - offsets[length_type::from], room); });
      }

      if constexpr (constexpr auto position = traits::position_checksum<Frame>; position != traits::npos)
      {
        using checksum_type = std::tuple_element_t<position, fields_type>;

        output.patch(offsets[position], [&](std::span<std::uint8_t> room) { return checksum_type::encode(checksum_type::calculate(output.written(offsets[checksum_type::from], offsets[checksum_type::to + 1])), room); });
      }

      m_result = output.frame();
    }

  private:
    using fields_type = typename Frame::fields_type;

    using match_policy_type = typename std::conditional_t<std::is_void_v<Message>, content<match::always>, Message>::match_policy_type;

    static constexpr std::size_t field_count = std::tuple_size_v<fields_type>;

  private:
    std::span<std::uint8_t> m_bytes;
    result_type&            m_result;

  private:
    template<typename Field, typename... Given>
    void write_field(detail::output& output, Given&... given)
    {
      if constexpr (traits::is_contents<Field>)
        write_message(output, Message{}, given...);
      else if constexpr (traits::is_field<Field>)
      {
        using condition_type = decltype(detail::find_condition<Field::id>(match_policy_type{}));

        if constexpr (std::same_as<condition_type, match::always>)
          detail::write_field<split::implicit, Field, check::unbounded>(output, given...);
        else
          write_key<Field, condition_type::value>(output, given...);
      }
      else if constexpr (traits::is_length<Field> || traits::is_checksum<Field>)
        output.skip(Field::size_policy_type::size);
      else
        output.write([](std::span<std::uint8_t> room) { return Field::encode(room); });
    }

    // The fields of a message stand next to each other, like the members of an implicit tuple.
    template<typename MatchPolicy, typename... Fields, typename... Given>
    void write_message(detail::output& output, const content<MatchPolicy, Fields...>&, Given&... given)
    {
      (detail::write_field<split::implicit, Fields, check::unbounded>(output, given...), ...);
    }

    // Writes a field of the header with the value that the message requires. The callback can only name its quotes.
    template<typename Field, auto Value, typename... Given>
    void write_key(detail::output& output, Given&...)
    {
      using element_type = typename Field::element_type;

      constexpr typename element_type::value_type value{Value};

      if constexpr (constexpr auto position = detail::find_given<Field, Given...>(); position != traits::npos)
      {
        using given_type = std::tuple_element_t<position, std::tuple<Given...>>;
        static_assert(!given_type::holds_value, "writer: the message sets this field itself");

        detail::write_position<split::implicit, element_type, check::unbounded, typename given_type::quote_type>(output, value);
      }
      else
        detail::write_position<split::implicit, element_type, check::unbounded, void>(output, value);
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

      typename builder_type::result_type result = std::unexpected(err::id::field_omitted);
      builder_type data{output, result};
      static_cast<void>(std::invoke(m_callback, data));

      return result;
    }

  private:
    Callback m_callback;
  };
}
