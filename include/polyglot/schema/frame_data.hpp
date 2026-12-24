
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
  class FrameData
  {
  public:
    explicit constexpr FrameData(const Container& container)
      : m_container{container}
    {

    }


    template<auto ID>
    constexpr decltype(auto) get() const
      requires (traits::position_id<ID, Container> != traits::npos)
    {
      const auto& field = traits::field<ID>(m_container);
      using Element = typename std::remove_cvref_t<decltype(field)>::ElementT;

      return view(static_cast<const Element&>(field));
    }

    // Requires Index < size().
    template<std::size_t Index>
    constexpr decltype(auto) get() const
      requires (traits::is_list<Container> && Index < Container::max_num)
    {
      return view(traits::field<Index>(m_container));
    }

    // Positions from size() through the capacity are cleared, not undefined.
    constexpr decltype(auto) operator[](std::size_t index) const
      requires traits::is_list<Container>
    {
      return view(traits::field(m_container, index));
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
    static constexpr decltype(auto) view(const Bytes<SizePolicy>& element)
    {
      return (element.value);
    }

    template<typename Element, typename SizePolicy, typename Codec>
    static constexpr decltype(auto) view(const Value<Element, SizePolicy, Codec>& element)
    {
      return (element.value);
    }

    template<typename Element, typename SizePolicy, typename... Cases>
    static constexpr decltype(auto) view(const Enum<Element, SizePolicy, Cases...>& element)
    {
      return (element.value);
    }

    template<typename SizePolicy, typename SplitPolicy, typename... Fields>
    static constexpr auto view(const Tuple<SizePolicy, SplitPolicy, Fields...>& element)
    {
      return FrameData<Tuple<SizePolicy, SplitPolicy, Fields...>>{element};
    }

    template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
    static constexpr auto view(const List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& element)
    {
      return FrameData<List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>{element};
    }

    const Container& m_container;
  };

  // A frame and the message it carries, read through one scope. The schema excludes an ID that both declare.
  template<typename... Fields, typename MatchPolicy, typename... Members>
  class FrameData<Frame<Fields...>, Content<MatchPolicy, Members...>>
  {
  public:
    using FrameT   = Frame<Fields...>;
    using MessageT = Content<MatchPolicy, Members...>;

    explicit constexpr FrameData(const FrameT& frame, const MessageT& message)
      : m_frame{frame}
      , m_message{message}
    {

    }

    template<auto ID>
    constexpr decltype(auto) get() const
      requires (traits::position_id<ID, FrameT> != traits::npos || traits::position_id<ID, MessageT> != traits::npos)
    {
      if constexpr (traits::position_id<ID, MessageT> != traits::npos)
        return m_message.template get<ID>();
      else
        return m_frame.template get<ID>();
    }

  private:
    FrameData<FrameT>   m_frame;
    FrameData<MessageT> m_message;
  };
}
