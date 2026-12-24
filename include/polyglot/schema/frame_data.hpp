#pragma once

#include <cstddef>
#include <type_traits>

#include "fields/containers.hpp"
#include "fields/contents.hpp"
#include "fields/elements.hpp"
#include "traits/field.hpp"
#include "traits/position.hpp"
#include "frame.hpp"


namespace polyglot
{
  template<typename Container, typename Message = void>
  class frame_data
  {
  public:
    explicit constexpr frame_data(const Container& container)
      : m_container{container}
    {

    }


    template<auto Id>
    constexpr decltype(auto) get() const
      requires (traits::position_id<Id, Container> != traits::npos)
    {
      const auto& field = traits::get_field<Id>(m_container);
      using element_type = typename std::remove_cvref_t<decltype(field)>::element_type;

      return view(static_cast<const element_type&>(field));
    }

    // Requires Index < size().
    template<std::size_t Index>
    constexpr decltype(auto) get() const
      requires (traits::is_list<Container> && Index < Container::max_num)
    {
      return view(traits::get_field<Index>(m_container));
    }

    // Positions from size() through the capacity are cleared, not undefined.
    constexpr decltype(auto) operator[](std::size_t index) const
      requires traits::is_list<Container>
    {
      return view(traits::get_field(m_container, index));
    }

    constexpr std::size_t size() const
      requires traits::is_list<Container>
    {
      return m_container.count;
    }

    constexpr bool empty() const
      requires traits::is_list<Container>
    {
      return size() == 0;
    }

  private:
    template<typename SizePolicy>
    static constexpr decltype(auto) view(const bytes<SizePolicy>& element)
    {
      return (element.value);
    }

    template<typename Element, typename SizePolicy, typename Codec>
    static constexpr decltype(auto) view(const value<Element, SizePolicy, Codec>& element)
    {
      return (element.value);
    }

    template<typename Element, typename SizePolicy, typename... Cases>
    static constexpr decltype(auto) view(const enumeration<Element, SizePolicy, Cases...>& element)
    {
      return (element.value);
    }

    template<typename SizePolicy, typename SplitPolicy, typename... Fields>
    static constexpr auto view(const tuple<SizePolicy, SplitPolicy, Fields...>& element)
    {
      return frame_data<tuple<SizePolicy, SplitPolicy, Fields...>>{element};
    }

    template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
    static constexpr auto view(const list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& element)
    {
      return frame_data<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>{element};
    }

    const Container& m_container;
  };

  // A frame and the message it carries, read through one scope. The schema excludes an ID that both declare.
  template<typename... Fields, typename MatchPolicy, typename... Members>
  class frame_data<frame<Fields...>, content<MatchPolicy, Members...>>
  {
  public:
    using frame_type   = frame<Fields...>;
    using message_type = content<MatchPolicy, Members...>;

    explicit constexpr frame_data(const frame_type& frame, const message_type& message)
      : m_frame{frame}
      , m_message{message}
    {

    }

    template<auto Id>
    constexpr decltype(auto) get() const
      requires (traits::position_id<Id, frame_type> != traits::npos || traits::position_id<Id, message_type> != traits::npos)
    {
      if constexpr (traits::position_id<Id, message_type> != traits::npos)
        return m_message.template get<Id>();
      else
        return m_frame.template get<Id>();
    }

  private:
    frame_data<frame_type>   m_frame;
    frame_data<message_type> m_message;
  };
}
