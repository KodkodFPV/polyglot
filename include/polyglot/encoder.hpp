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
#include "schema/fields/containers.hpp"
#include "schema/fields/contents.hpp"
#include "schema/fields/elements.hpp"
#include "schema/fields/framing.hpp"
#include "schema/frame.hpp"
#include "schema/policy/match.hpp"
#include "schema/policy/split.hpp"
#include "schema/traits/identity.hpp"
#include "schema/traits/position.hpp"

#include "encoder/container.hpp"
#include "encoder/given.hpp"
#include "encoder/list.hpp"
#include "encoder/output.hpp"


namespace polyglot
{
  //! @addtogroup calls
  //! @{

  namespace detail
  {
    //! Do the contents list this message?
    template<typename Contents, typename Message>
    inline constexpr bool has_message = false;

    //! The message must be one of them.
    template<typename... Messages, typename Message>
    inline constexpr bool has_message<contents<Messages...>, Message> = (std::same_as<Messages, Message> || ...);

    //! Does the frame list this message? Without contents, the message must be void.
    template<typename Frame, typename Message>
    consteval bool carries_message()
    {
      if constexpr (constexpr auto position = traits::position_contents<Frame>; position != traits::npos)
        return has_message<std::tuple_element_t<position, typename Frame::fields_type>, Message>;
      else
        return std::is_void_v<Message>;
    }

    // Each find_condition() overload returns the condition of a match policy on the field with this ID, or match::always if there is none.

    //! There is no condition to search.
    template<auto Id>
    consteval match::always find_condition(const match::always&)
    {
      return {};
    }

    //! Searches the conditions of a match::all.
    template<auto Id, typename... Conditions>
    consteval auto find_condition(const match::all<Conditions...>&)
    {
      if constexpr (constexpr auto position = traits::find_position(std::array{traits::detail::is_same_id<Id, Conditions::id>()...}); position != traits::npos)
        return std::tuple_element_t<position, std::tuple<Conditions...>>{};
      else
        return match::always{};
    }

    //! Searches the only condition of a match::equals.
    template<auto Id, auto Key, auto Value>
    consteval auto find_condition(const match::equals<Key, Value>&)
    {
      return find_condition<Id>(match::all<match::equals<Key, Value>>{});
    }
  }

  /**
   * The argument of the callback of an encoder. The callback fills the frame through it.
   *
   * @tparam Frame    The schema, a polyglot::frame.
   * @tparam Message  The content that is written, or void for a frame without contents.
   */
  template<typename Frame, typename Message = void>
  class frame_builder
  {
  public:
    //! The encoder creates the builder for the output of process().
    explicit frame_builder(std::span<std::uint8_t> bytes)
      : m_bytes{bytes}
    {

    }

    frame_builder(const frame_builder&) = delete;
    frame_builder& operator=(const frame_builder&) = delete;

    /**
     * Writes the whole frame from the values of its fields. Call it once, and return its result from the callback.
     *
     * `return data.fill(set<1>(42), set<2, double_quote>("home"));`
     *
     * The encoder itself sets the length, the checksum, and the fields that select the message. `set<3, double_quote>()` only names the quotes of such a field, which size::quoted requires.
     *
     * @param given  A polyglot::set for every other field of the frame and of the message, in any order. A missing, repeated, or unknown one does not compile.
     *
     * @return The bytes of the frame, as a view of the output of encoder::process().
     * @retval err::codec::output_buffer_too_small, err::field::output_buffer_too_small  The output has no room for the frame, or a value is too wide for its field.
     * @retval err::encoder, err::field, err::codec  Another error, also one of an own codec, for example of a value that does not fit its field. The first one counts.
     */
    template<typename... Given>
    [[nodiscard]] std::expected<std::span<const std::uint8_t>, error> fill(Given&&... given)
    {
      detail::validate_given<Given...>(std::type_identity<Frame>{}, std::type_identity<Message>{});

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

      return output.frame();
    }

  private:
    using fields_type = typename Frame::fields_type;

    using match_policy_type = typename std::conditional_t<std::is_void_v<Message>, content<match::always>, Message>::match_policy_type;

    static constexpr std::size_t field_count = std::tuple_size_v<fields_type>;

  private:
    std::span<std::uint8_t> m_bytes;

  private:
    //! Writes one member of the frame, or leaves room for its length or checksum.
    template<typename Field, typename... Given>
    void write_field(detail::output& output, Given&... given)
    {
      if constexpr (traits::is_contents<Field>)
        write_message(output, Message{}, given...);
      else if constexpr (traits::is_field<Field>)
      {
        using condition_type = decltype(detail::find_condition<Field::id>(match_policy_type{}));

        if constexpr (std::same_as<condition_type, match::always>)
          detail::write_field<split::implicit, Field>(output, given...);
        else
          write_key<Field, condition_type::value>(output, given...);
      }
      else if constexpr (traits::is_length<Field> || traits::is_checksum<Field>)
        output.skip(Field::size_policy_type::size);
      else
        output.write([](std::span<std::uint8_t> room) { return Field::encode(room); });
    }

    //! The fields of a message stand next to each other, like the members of an implicit tuple.
    template<typename MatchPolicy, typename... Fields, typename... Given>
    void write_message(detail::output& output, const content<MatchPolicy, Fields...>&, Given&... given)
    {
      (detail::write_field<split::implicit, Fields>(output, given...), ...);
    }

    //! Writes a field of the header with the value that the message requires. The callback can only name its quotes.
    template<typename Field, auto Value, typename... Given>
    void write_key(detail::output& output, Given&...)
    {
      using element_type = typename Field::element_type;

      constexpr typename element_type::value_type value{Value};

      if constexpr (constexpr auto position = detail::find_given<Field, Given...>(); position != traits::npos)
      {
        using given_type = std::tuple_element_t<position, std::tuple<Given...>>;
        static_assert(!given_type::holds_value, "encoder: the message sets this field itself");

        detail::write_position<split::implicit, element_type, typename given_type::quote_type>(output, value);
      }
      else
        detail::write_position<split::implicit, element_type, void>(output, value);
    }
  };

  /**
   * Writes frames of one schema from the values that a callback gives.
   *
   * It never allocates. It adds everything around the values: markers, separators, terminators, escapes, sizes, and the checksum.
   *
   * `polyglot::encoder encoder{frame{}, [&](auto& data) { return data.fill(polyglot::set<1>(letters)); }};`
   *
   * @tparam Frame     The schema, a polyglot::frame. An invalid one does not compile.
   * @tparam Callback  Accepts `frame_builder<Frame>&`, or `frame_builder<Frame, Message>&` for each message that is written.
   *                   Returns the result of frame_builder::fill(), or an error of its own.
   */
  template<typename Frame, typename Callback>
  class encoder
  {
  public:
    /**
     * Takes the schema from the type of the first argument, and stores the callback.
     *
     * @param callback  Runs once for each call of process().
     */
    explicit encoder(Frame, Callback callback)
      : m_callback{std::move(callback)}
    {
      check::validate_structure(std::type_identity<Frame>{});
    }

    /**
     * Calls the callback, and writes one frame at the start of the output.
     *
     * The encoder does not search the values: a text that ends at a separator, a terminator, or a marker must not contain it. In quotes of its own it may, and if they have an escape, it may contain their closing marker as well.
     *
     * @tparam Message  The content to write, one of those that the frame lists. Leave it out for a frame without contents.
     *
     * @param output  The memory for the frame. No value may stand in it. After an error, its bytes are unspecified.
     *
     * @return The bytes of the frame, as a view of the output.
     * @retval err::codec::output_buffer_too_small, err::field::output_buffer_too_small  The output has no room for the frame, or a value is too wide for its field.
     * @retval err::encoder, err::field, err::codec  Another error of a value, or the one that an own codec or the callback returned.
     */
    template<typename Message = void>
    std::expected<std::span<const std::uint8_t>, error> process(std::span<std::uint8_t> output)
    {
      static_assert(detail::carries_message<Frame, Message>(), "encoder: process must name a message of the frame, and none without contents: process<Message>(output)");

      using builder_type = frame_builder<Frame, Message>;
      static_assert(std::is_invocable_r_v<std::expected<std::span<const std::uint8_t>, error>, Callback&, builder_type&>, "encoder: callback must accept the frame_builder and return the result of fill: return data.fill(...)");

      builder_type data{output};

      return std::invoke(m_callback, data);
    }

  private:
    Callback m_callback;
  };

  //! @}
}
