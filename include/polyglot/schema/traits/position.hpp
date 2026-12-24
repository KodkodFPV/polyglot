#pragma once

#include <cstddef>
#include <concepts>
#include <array>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/frame.hpp>

#include "identity.hpp"


namespace polyglot::traits
{
  inline constexpr std::size_t npos = static_cast<std::size_t>(-1);

  namespace detail
  {
    template<auto First, auto Second>
    consteval bool is_same_id()
    {
      if constexpr (std::same_as<decltype(First), decltype(Second)>)
        return First == Second;
      else
        return false;
    }
  }

  // Helpers section
  template<std::size_t N>
  consteval std::size_t find_position(const std::array<bool, N>& found)
  {
    for (std::size_t i = 0; i < found.size(); ++i)
      if (found[i])
        return i;

    return npos;
  }
  // ===============

  // Containers section
  template<auto Id, typename T>
  inline constexpr std::size_t position_id = npos;

  template<auto Id, typename... Fields>
  inline constexpr std::size_t position_id<Id, frame<Fields...>> = find_position(std::array<bool, sizeof...(Fields)>{[]
  {
    if constexpr (is_field<Fields>)
      return detail::is_same_id<Fields::id, Id>();
    else
      return false;
  }()...});

  template<auto Id, typename SizePolicy, typename SplitPolicy, typename... Fields>
  inline constexpr std::size_t position_id<Id, tuple<SizePolicy, SplitPolicy, Fields...>> = find_position(std::array<bool, sizeof...(Fields)>{[]
  {
    if constexpr (is_field<Fields>)
      return detail::is_same_id<Fields::id, Id>();
    else
      return false;
  }()...});

  template<auto Id, typename MatchPolicy, typename... Fields>
  inline constexpr std::size_t position_id<Id, content<MatchPolicy, Fields...>> = find_position(std::array<bool, sizeof...(Fields)>{detail::is_same_id<Fields::id, Id>()...});
  // =================

  // Fields section
  template<typename T>
  inline constexpr std::size_t position_contents = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_contents<frame<Fields...>> = find_position(std::array{is_contents<Fields>...});

  template<typename T>
  inline constexpr std::size_t position_start = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_start<frame<Fields...>> = find_position(std::array{is_start<Fields>...});

  template<typename T>
  inline constexpr std::size_t position_stop = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_stop<frame<Fields...>> = find_position(std::array{is_stop<Fields>...});

  template<typename T>
  inline constexpr std::size_t position_delimiter = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_delimiter<frame<Fields...>> = find_position(std::array{is_delimiter<Fields>...});

  template<typename T>
  inline constexpr std::size_t position_length = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_length<frame<Fields...>> = find_position(std::array{is_length<Fields>...});

  template<typename T>
  inline constexpr std::size_t position_checksum = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_checksum<frame<Fields...>> = find_position(std::array{is_checksum<Fields>...});
  // ==============
}
