#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <string_view>
#include <span>
#include <expected>

#include <polyglot/frame_data/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/position.hpp>

#include "decoder/quote.hpp"
#include "decoder/storage.hpp"


namespace polyglot
{
  //! @addtogroup calls
  //! @{

  /**
   * Reads a parsed frame, or a container in it.
   *
   * It is a view. The next decoder::process() overwrites its values, and spans refer to the data that the application passed to the decoder.
   * Copy what must live longer than the callback.
   *
   * @tparam Container  What is read: a frame, a tuple, or a list.
   * @tparam Message    The content that the frame carries, or void for a frame without contents.
   */
  template<typename Container, typename Message = void>
  class frame_data
  {
    template<auto Id>
    using field_type = std::remove_cvref_t<decltype(detail::get_field<Id>(std::declval<const detail::storage<Container>&>()))>;

  public:
    //! The decoder creates the view of its storage.
    explicit constexpr frame_data(const detail::storage<Container>& storage)
      : m_storage{storage}
    {

    }

    /**
     * Reads a field of the frame or the tuple.
     *
     * @tparam Id  The ID of the field. One that the frame or tuple does not have does not compile.
     *
     * @return For a single value a `const std::optional<T>&`, which is empty at an omitted position or for an absent optional field. For a container its frame_data.
     */
    template<auto Id>
    constexpr decltype(auto) get() const
      requires (traits::position_id<Id, Container> != traits::npos && !detail::is_text<field_type<Id>>)
    {
      return view(detail::get_field<Id>(m_storage));
    }

    /**
     * Copies a text, which is a value of the type `std::string_view`, without its escapes and padding.
     *
     * @tparam Id  The ID of the field.
     *
     * @param output  The memory for the text.
     *
     * @return The text, as a view of the output.
     * @retval err::data::omitted                  The position is omitted, or the optional field is absent.
     * @retval err::data::output_buffer_too_small  The output is too small.
     */
    template<auto Id>
    std::expected<std::string_view, data_error> get(std::span<char> output) const
      requires (traits::position_id<Id, Container> != traits::npos && detail::is_text<field_type<Id>>)
    {
      return copy(detail::get_field<Id>(m_storage), output);
    }

    /**
     * Reads an element of the list.
     *
     * @param index  Less than the capacity of the list. The positions from size() on are empty.
     *
     * @return For a single value a `const std::optional<T>&`, which is empty at an omitted position. For a container its frame_data.
     */
    constexpr decltype(auto) operator[](std::size_t index) const
      requires (traits::is_list<Container> && !detail::is_text<detail::storage<typename Container::element_type>>)
    {
      return view(m_storage.elements[index]);
    }

    /**
     * Copies a text of the list without its escapes and padding.
     *
     * @param index   Less than the capacity of the list.
     * @param output  The memory for the text.
     *
     * @return The text, as a view of the output.
     * @retval err::data::omitted                  The position is omitted, or stands behind the last element.
     * @retval err::data::output_buffer_too_small  The output is too small.
     */
    std::expected<std::string_view, data_error> get(std::size_t index, std::span<char> output) const
      requires (traits::is_list<Container> && detail::is_text<detail::storage<typename Container::element_type>>)
    {
      return copy(m_storage.elements[index], output);
    }

    //! The number of elements of the list, including omitted ones.
    constexpr std::size_t size() const
      requires traits::is_list<Container>
    {
      return m_storage.count;
    }

    //! Does the list have no elements?
    constexpr bool empty() const
      requires traits::is_list<Container>
    {
      return size() == 0;
    }

  private:
    //! Copies a text, unless its position is omitted.
    template<typename Element>
    static std::expected<std::string_view, data_error> copy(const detail::storage<Element>& element, std::span<char> output)
    {
      if (!element.value)
        return std::unexpected(err::data::omitted);

      return detail::copy_text(*element.value, element.quote, output);
    }

    //! Returns the value of an element.
    template<typename Element>
      requires (!concepts::is_divided<Element>)
    static constexpr const auto& view(const detail::storage<Element>& element)
    {
      return element.value;
    }

    //! Returns the view of a tuple.
    template<typename SizePolicy, typename SplitPolicy, typename... Fields>
    static constexpr auto view(const detail::storage<tuple<SizePolicy, SplitPolicy, Fields...>>& element)
    {
      return frame_data<tuple<SizePolicy, SplitPolicy, Fields...>>{element};
    }

    //! Returns the view of a list.
    template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
    static constexpr auto view(const detail::storage<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>& element)
    {
      return frame_data<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>{element};
    }

    const detail::storage<Container>& m_storage;
  };

  /**
   * Reads a parsed frame together with the message that it carries.
   *
   * The fields of both are read by their IDs. Do not use this view after the next decoder::process(), which may store another message.
   *
   * @tparam Fields       The fields of the frame.
   * @tparam MatchPolicy  The policy that selected the message.
   * @tparam Members      The fields of the message.
   */
  template<typename... Fields, typename MatchPolicy, typename... Members>
  class frame_data<frame<Fields...>, content<MatchPolicy, Members...>>
  {
  public:
    using frame_type   = frame<Fields...>;
    using message_type = content<MatchPolicy, Members...>;

    //! The part that declares the ID.
    template<auto Id>
    using scope_type = std::conditional_t<traits::position_id<Id, message_type> != traits::npos, frame_data<message_type>, frame_data<frame_type>>;

    //! The decoder creates the view of its storage.
    explicit constexpr frame_data(const detail::storage<frame_type>& frame, const detail::storage<message_type>& message)
      : m_frame{frame}
      , m_message{message}
    {

    }

    /**
     * Reads a field of the frame or of the message.
     *
     * @tparam Id  The ID of the field. One that neither of them has does not compile.
     *
     * @return For a single value a `const std::optional<T>&`, which is empty at an omitted position or for an absent optional field. For a container its frame_data.
     */
    template<auto Id>
    constexpr decltype(auto) get() const
      requires requires(const scope_type<Id>& scope) { scope.template get<Id>(); }
    {
      return get_scope<Id>().template get<Id>();
    }

    /**
     * Copies a text of the frame or of the message without its escapes and padding.
     *
     * @tparam Id  The ID of the field.
     *
     * @param output  The memory for the text.
     *
     * @return The text, as a view of the output.
     * @retval err::data::omitted                  The position is omitted, or the optional field is absent.
     * @retval err::data::output_buffer_too_small  The output is too small.
     */
    template<auto Id>
    std::expected<std::string_view, data_error> get(std::span<char> output) const
      requires requires(const scope_type<Id>& scope) { scope.template get<Id>(output); }
    {
      return get_scope<Id>().template get<Id>(output);
    }

  private:
    //! Returns the part that declares the ID.
    template<auto Id>
    constexpr const scope_type<Id>& get_scope() const
    {
      if constexpr (std::same_as<scope_type<Id>, frame_data<message_type>>)
        return m_message;
      else
        return m_frame;
    }

    frame_data<frame_type>   m_frame;
    frame_data<message_type> m_message;
  };

  //! @}
}
