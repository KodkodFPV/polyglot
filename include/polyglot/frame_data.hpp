#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <algorithm>
#include <string_view>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/position.hpp>

#include "parser/reader.hpp"
#include "parser/storage.hpp"


namespace polyglot
{
  namespace detail
  {
    // Copies a text without the escapes of its quote. Without a quote, it is copied as it is.
    inline std::expected<std::string_view, err::id> copy_text(std::string_view text, const size::active_quote* quote, std::span<char> output)
    {
      const std::span bytes{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
      reader input{bytes, bytes.size()};

      std::size_t size = 0;
      while (!input.is_finished())
      {
        const auto escaped = quote ? input.escaped_width(*quote).value_or(0) : 0; // A complete input has no open question.
        if (escaped > 0)
          input.advance(quote->escape.size());

        const auto sequence = *input.take(std::max<std::size_t>(escaped, 1));
        if (sequence.size() > output.size() - size)
          return std::unexpected(err::id::codec_value_out_of_range);

        std::ranges::copy(sequence, output.subspan(size).begin());
        size += sequence.size();
      }

      return std::string_view{output.data(), size};
    }
  }

  template<typename Container, typename Message = void>
  class frame_data
  {
    template<auto Id>
    using field_type = std::remove_cvref_t<decltype(detail::get_field<Id>(std::declval<const detail::storage<Container>&>()))>;

  public:
    explicit constexpr frame_data(const detail::storage<Container>& storage)
      : m_storage{storage}
    {

    }


    template<auto Id>
    constexpr decltype(auto) get() const
      requires (traits::position_id<Id, Container> != traits::npos && !detail::is_text<field_type<Id>>)
    {
      return view(detail::get_field<Id>(m_storage));
    }

    // Copies a text to the output without the escapes of its enclosure. The result refers to the output.
    template<auto Id>
    std::expected<std::string_view, err::id> get(std::span<char> output) const
      requires (traits::position_id<Id, Container> != traits::npos && detail::is_text<field_type<Id>>)
    {
      return copy(detail::get_field<Id>(m_storage), output);
    }

    // Positions from size() through the capacity are cleared, not undefined.
    constexpr decltype(auto) operator[](std::size_t index) const
      requires (traits::is_list<Container> && !detail::is_text<detail::storage<typename Container::element_type>>)
    {
      return view(m_storage.elements[index]);
    }

    std::expected<std::string_view, err::id> get(std::size_t index, std::span<char> output) const
      requires (traits::is_list<Container> && detail::is_text<detail::storage<typename Container::element_type>>)
    {
      return copy(m_storage.elements[index], output);
    }

    constexpr std::size_t size() const
      requires traits::is_list<Container>
    {
      return m_storage.count;
    }

    constexpr bool empty() const
      requires traits::is_list<Container>
    {
      return size() == 0;
    }

  private:
    template<typename Element>
    static std::expected<std::string_view, err::id> copy(const detail::storage<Element>& element, std::span<char> output)
    {
      if (!element.value)
        return std::unexpected(err::id::field_omitted);

      return detail::copy_text(*element.value, element.quote, output);
    }

    template<typename Element>
      requires (!concepts::is_divided<Element>)
    static constexpr const auto& view(const detail::storage<Element>& element)
    {
      return element.value;
    }

    template<typename SizePolicy, typename SplitPolicy, typename... Fields>
    static constexpr auto view(const detail::storage<tuple<SizePolicy, SplitPolicy, Fields...>>& element)
    {
      return frame_data<tuple<SizePolicy, SplitPolicy, Fields...>>{element};
    }

    template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
    static constexpr auto view(const detail::storage<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>& element)
    {
      return frame_data<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>{element};
    }

    const detail::storage<Container>& m_storage;
  };

  // A frame and the message it carries, read through one scope. The schema excludes an ID that both declare.
  template<typename... Fields, typename MatchPolicy, typename... Members>
  class frame_data<frame<Fields...>, content<MatchPolicy, Members...>>
  {
  public:
    using frame_type   = frame<Fields...>;
    using message_type = content<MatchPolicy, Members...>;

    // The part that declares the ID.
    template<auto Id>
    using scope_type = std::conditional_t<traits::position_id<Id, message_type> != traits::npos, frame_data<message_type>, frame_data<frame_type>>;

    explicit constexpr frame_data(const detail::storage<frame_type>& frame, const detail::storage<message_type>& message)
      : m_frame{frame}
      , m_message{message}
    {

    }

    template<auto Id>
    constexpr decltype(auto) get() const
      requires requires(const scope_type<Id>& scope) { scope.template get<Id>(); }
    {
      return get_scope<Id>().template get<Id>();
    }

    template<auto Id>
    std::expected<std::string_view, err::id> get(std::span<char> output) const
      requires requires(const scope_type<Id>& scope) { scope.template get<Id>(output); }
    {
      return get_scope<Id>().template get<Id>(output);
    }

  private:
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
}
