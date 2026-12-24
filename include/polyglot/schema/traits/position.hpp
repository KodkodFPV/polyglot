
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
    consteval bool same_id()
    {
      if constexpr (std::same_as<decltype(First), decltype(Second)>)
        return First == Second;
      else
        return false;
    }
  }

  // Helpers section
  template<std::size_t N>
  consteval std::size_t position(const std::array<bool, N>& found)
  {
    for (std::size_t i = 0; i < found.size(); ++i)
      if (found[i])
        return i;

    return npos;
  }
  // ===============

  // Containers section
  template<auto ID, typename T>
  inline constexpr std::size_t position_id = npos;

  template<auto ID, typename... Fields>
  inline constexpr std::size_t position_id<ID, Frame<Fields...>> = position(std::array<bool, sizeof...(Fields)>{[]
  {
    if constexpr (is_field<Fields>)
      return detail::same_id<Fields::id, ID>();
    else
      return false;
  }()...});

  template<auto ID, typename SizePolicy, typename SplitPolicy, typename... Fields>
  inline constexpr std::size_t position_id<ID, Tuple<SizePolicy, SplitPolicy, Fields...>> = position(std::array<bool, sizeof...(Fields)>{[]
  {
    if constexpr (is_field<Fields>)
      return detail::same_id<Fields::id, ID>();
    else
      return false;
  }()...});

  template<auto ID, typename MatchPolicy, typename... Fields>
  inline constexpr std::size_t position_id<ID, Content<MatchPolicy, Fields...>> = position(std::array<bool, sizeof...(Fields)>{detail::same_id<Fields::id, ID>()...});
  // =================

  // Fields section
  template<typename T>
  inline constexpr std::size_t position_contents = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_contents<Frame<Fields...>> = position(std::array{is_contents<Fields>...});

  template<typename T>
  inline constexpr std::size_t position_start = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_start<Frame<Fields...>> = position(std::array{is_start<Fields>...});

  template<typename T>
  inline constexpr std::size_t position_stop = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_stop<Frame<Fields...>> = position(std::array{is_stop<Fields>...});

  template<typename T>
  inline constexpr std::size_t position_delimiter = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_delimiter<Frame<Fields...>> = position(std::array{is_delimiter<Fields>...});

  template<typename T>
  inline constexpr std::size_t position_length = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_length<Frame<Fields...>> = position(std::array{is_length<Fields>...});

  template<typename T>
  inline constexpr std::size_t position_checksum = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_checksum<Frame<Fields...>> = position(std::array{is_checksum<Fields>...});
  // ==============
}
