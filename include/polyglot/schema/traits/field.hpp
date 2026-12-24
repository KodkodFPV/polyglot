#pragma once

#include <cstddef>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/frame.hpp>

#include "position.hpp"


namespace polyglot::traits
{
  // Containers section
  template<auto ID, typename SizePolicy, typename SplitPolicy, typename... Fields>
  constexpr decltype(auto) field(Tuple<SizePolicy, SplitPolicy, Fields...>& tuple)
    requires (position_id<ID, Tuple<SizePolicy, SplitPolicy, Fields...>> != npos)
  {
    return std::get<position_id<ID, Tuple<SizePolicy, SplitPolicy, Fields...>>>(tuple.elements);
  }

  template<auto ID, typename SizePolicy, typename SplitPolicy, typename... Fields>
  constexpr decltype(auto) field(const Tuple<SizePolicy, SplitPolicy, Fields...>& tuple)
    requires (position_id<ID, Tuple<SizePolicy, SplitPolicy, Fields...>> != npos)
  {
    return std::get<position_id<ID, Tuple<SizePolicy, SplitPolicy, Fields...>>>(tuple.elements);
  }

  template<std::size_t Index, typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  constexpr Element& field(List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& list)
    requires (Index < MaxNum)
  {
    return list.elements[Index];
  }

  template<std::size_t Index, typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  constexpr const Element& field(const List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& list)
    requires (Index < MaxNum)
  {
    return list.elements[Index];
  }

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  constexpr Element& field(List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& list, std::size_t index)
  {
    return list.elements[index];
  }

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  constexpr const Element& field(const List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& list, std::size_t index)
  {
    return list.elements[index];
  }

  template<auto ID, typename MatchPolicy, typename... Fields>
  constexpr decltype(auto) field(const Content<MatchPolicy, Fields...>& message)
    requires (position_id<ID, Content<MatchPolicy, Fields...>> != npos)
  {
    return std::get<position_id<ID, Content<MatchPolicy, Fields...>>>(message.fields);
  }
  // ==================

  // Framing section
  template<typename... Fields>
  constexpr decltype(auto) field_start(const Frame<Fields...>& frame)
    requires (position_start<Frame<Fields...>> != npos)
  {
    return std::get<position_start<Frame<Fields...>>>(frame.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) field_stop(const Frame<Fields...>& frame)
    requires (position_stop<Frame<Fields...>> != npos)
  {
    return std::get<position_stop<Frame<Fields...>>>(frame.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) field_delimiter(const Frame<Fields...>& frame)
    requires (position_delimiter<Frame<Fields...>> != npos)
  {
    return std::get<position_delimiter<Frame<Fields...>>>(frame.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) field_length(const Frame<Fields...>& frame)
    requires (position_length<Frame<Fields...>> != npos)
  {
    return std::get<position_length<Frame<Fields...>>>(frame.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) field_checksum(const Frame<Fields...>& frame)
    requires (position_checksum<Frame<Fields...>> != npos)
  {
    return std::get<position_checksum<Frame<Fields...>>>(frame.fields);
  }
  // ===============

  // Elements section
  template<auto ID, typename... Fields>
  constexpr decltype(auto) field(Frame<Fields...>& frame)
    requires (position_id<ID, Frame<Fields...>> != npos)
  {
    return std::get<position_id<ID, Frame<Fields...>>>(frame.fields);
  }

  template<auto ID, typename... Fields>
  constexpr decltype(auto) field(const Frame<Fields...>& frame)
    requires (position_id<ID, Frame<Fields...>> != npos)
  {
    return std::get<position_id<ID, Frame<Fields...>>>(frame.fields);
  }
  // ================
}
