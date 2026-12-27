#pragma once

#include <cstddef>
#include <array>
#include <optional>
#include <tuple>

#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/frame.hpp>

#include "position.hpp"
#include "size_policy.hpp"
#include "split_policy.hpp"


namespace polyglot::traits
{
  // The width that the size policy itself states, or zero.
  template<typename T>
  inline constexpr std::size_t fixed_size = 0;

  template<typename T>
    requires is_size_policy_fixed<typename T::size_policy_type>
  inline constexpr std::size_t fixed_size<T> = T::size_policy_type::size;

  // The width of the fields in [begin, end), or nothing if one of them has no fixed size or there is no such range.
  template<typename... Fields>
  consteval std::optional<std::size_t> fixed_width(std::size_t begin, std::size_t end)
  {
    constexpr std::array<std::size_t, sizeof...(Fields)> sizes{fixed_size<Fields>...};

    if (begin > end || end > sizes.size())
      return std::nullopt;

    std::size_t total = 0;
    for (auto i = begin; i < end; ++i)
    {
      if (sizes[i] == 0)
        return std::nullopt;

      total += sizes[i];
    }

    return total;
  }

  // Does the end of a field depend on what follows it? For contents, it does if one of its messages holds such a field.
  template<typename T>
  inline constexpr bool is_open_ended = is_size_policy_open_ended<typename T::size_policy_type>;

  template<typename MatchPolicy, typename... Fields>
  inline constexpr bool is_open_ended<content<MatchPolicy, Fields...>> = (is_open_ended<Fields> || ...);

  template<typename... Messages>
  inline constexpr bool is_open_ended<contents<Messages...>> = (is_open_ended<Messages> || ...);

  // The terminal marker that can end a region of the frame: stop, or delimiter when there is no stop.
  template<typename T>
  inline constexpr std::size_t position_marker = position_stop<T> != npos ? position_stop<T> : position_delimiter<T>;

  // Is the field at Index in the range of a length before it?
  template<std::size_t Index, typename Frame>
  inline constexpr bool is_covered = []
  {
    if constexpr (constexpr auto length = position_length<Frame>; length != npos && length < Index)
    {
      using length_type = std::tuple_element_t<length, typename Frame::fields_type>;
      return length_type::from <= Index && Index <= length_type::to;
    }
    else
      return false;
  }();

  namespace detail
  {
    template<std::size_t Index, typename... Fields>
    consteval std::optional<std::size_t> find_suffix_width()
    {
      using frame_type = frame<Fields...>;

      if constexpr (!is_open_ended<std::tuple_element_t<Index, std::tuple<Fields...>>>)
        return 0;
      else if constexpr (is_covered<Index, frame_type>)
        return fixed_width<Fields...>(Index + 1, std::tuple_element_t<position_length<frame_type>, std::tuple<Fields...>>::to + 1);
      else
        return fixed_width<Fields...>(Index + 1, position_marker<frame_type>);
    }
  }

  // The width that the field at Index leaves to those behind it in its region, or nothing if its end cannot be found.
  // Only an open-ended field leaves any: the others find their own end.
  template<std::size_t Index, typename T>
  inline constexpr std::optional<std::size_t> suffix_width = std::nullopt;

  template<std::size_t Index, typename... Fields>
  inline constexpr std::optional<std::size_t> suffix_width<Index, frame<Fields...>> = detail::find_suffix_width<Index, Fields...>();

  // The same for a member of a container. Fixed and delimited give every position its own slot.
  template<typename Split, std::size_t Index, typename... Fields>
  consteval std::optional<std::size_t> member_suffix_width()
  {
    if constexpr (is_split_policy_implicit<Split> && is_open_ended<std::tuple_element_t<Index, std::tuple<Fields...>>>)
      return fixed_width<Fields...>(Index + 1, sizeof...(Fields));
    else
      return 0;
  }
}
