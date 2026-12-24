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
  template<auto Id, typename SizePolicy, typename SplitPolicy, typename... Fields>
  constexpr decltype(auto) get_field(tuple<SizePolicy, SplitPolicy, Fields...>& container)
    requires (position_id<Id, tuple<SizePolicy, SplitPolicy, Fields...>> != npos)
  {
    return std::get<position_id<Id, tuple<SizePolicy, SplitPolicy, Fields...>>>(container.elements);
  }

  template<auto Id, typename SizePolicy, typename SplitPolicy, typename... Fields>
  constexpr decltype(auto) get_field(const tuple<SizePolicy, SplitPolicy, Fields...>& container)
    requires (position_id<Id, tuple<SizePolicy, SplitPolicy, Fields...>> != npos)
  {
    return std::get<position_id<Id, tuple<SizePolicy, SplitPolicy, Fields...>>>(container.elements);
  }

  template<std::size_t Index, typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  constexpr Element& get_field(list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& container)
    requires (Index < MaxNum)
  {
    return container.elements[Index];
  }

  template<std::size_t Index, typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  constexpr const Element& get_field(const list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& container)
    requires (Index < MaxNum)
  {
    return container.elements[Index];
  }

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  constexpr Element& get_field(list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& container, std::size_t index)
  {
    return container.elements[index];
  }

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  constexpr const Element& get_field(const list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& container, std::size_t index)
  {
    return container.elements[index];
  }

  template<auto Id, typename MatchPolicy, typename... Fields>
  constexpr decltype(auto) get_field(const content<MatchPolicy, Fields...>& message)
    requires (position_id<Id, content<MatchPolicy, Fields...>> != npos)
  {
    return std::get<position_id<Id, content<MatchPolicy, Fields...>>>(message.fields);
  }
  // ==================

  // Framing section
  template<typename... Fields>
  constexpr decltype(auto) get_start(const frame<Fields...>& root)
    requires (position_start<frame<Fields...>> != npos)
  {
    return std::get<position_start<frame<Fields...>>>(root.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) get_stop(const frame<Fields...>& root)
    requires (position_stop<frame<Fields...>> != npos)
  {
    return std::get<position_stop<frame<Fields...>>>(root.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) get_delimiter(const frame<Fields...>& root)
    requires (position_delimiter<frame<Fields...>> != npos)
  {
    return std::get<position_delimiter<frame<Fields...>>>(root.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) get_length(const frame<Fields...>& root)
    requires (position_length<frame<Fields...>> != npos)
  {
    return std::get<position_length<frame<Fields...>>>(root.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) get_checksum(const frame<Fields...>& root)
    requires (position_checksum<frame<Fields...>> != npos)
  {
    return std::get<position_checksum<frame<Fields...>>>(root.fields);
  }
  // ===============

  // Elements section
  template<auto Id, typename... Fields>
  constexpr decltype(auto) get_field(frame<Fields...>& root)
    requires (position_id<Id, frame<Fields...>> != npos)
  {
    return std::get<position_id<Id, frame<Fields...>>>(root.fields);
  }

  template<auto Id, typename... Fields>
  constexpr decltype(auto) get_field(const frame<Fields...>& root)
    requires (position_id<Id, frame<Fields...>> != npos)
  {
    return std::get<position_id<Id, frame<Fields...>>>(root.fields);
  }
  // ================
}
