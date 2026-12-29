#pragma once

#include <cstddef>
#include <array>
#include <optional>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/policy/size.hpp>
#include <polyglot/schema/policy/split.hpp>

#include "position.hpp"
#include "size_policy.hpp"
#include "split_policy.hpp"


namespace polyglot::traits
{
  //! Does something around the element have to end it? A closed one finds its own end.
  template<typename T>
  inline constexpr bool is_open = is_size_policy_open_ended<typename T::size_policy_type>;

  //! A field is open if its element is.
  template<auto Id, typename Element>
  inline constexpr bool is_open<field<Id, Element>> = is_open<Element>;

  //! A fixed number of closed elements ends a container. Behind a separator, only the surroundings tell whether the last one is omitted.
  template<typename... Fields>
  inline constexpr bool is_open<tuple<size::implicit, split::implicit, Fields...>> = (is_open<Fields> || ...);

  //! A list with a fixed count is open if its element is.
  template<typename Element, std::size_t N>
  inline constexpr bool is_open<list<Element, N, N, size::implicit, split::implicit>> = is_open<Element>;

  //! A message is open if one of its fields is.
  template<typename MatchPolicy, typename... Fields>
  inline constexpr bool is_open<content<MatchPolicy, Fields...>> = (is_open<Fields> || ...);

  //! Contents are open if one of the messages is.
  template<typename... Messages>
  inline constexpr bool is_open<contents<Messages...>> = (is_open<Messages> || ...);

  //! The width that the schema alone gives an element, or nothing.
  template<typename T>
  inline constexpr std::optional<std::size_t> known_width = std::nullopt;

  //! size::fixed states the width.
  template<typename T>
    requires is_size_policy_fixed<typename T::size_policy_type>
  inline constexpr std::optional<std::size_t> known_width<T> = T::size_policy_type::size;

  //! A field is as wide as its element.
  template<auto Id, typename Element>
  inline constexpr std::optional<std::size_t> known_width<field<Id, Element>> = known_width<Element>;

  //! The width of the fields in [begin, end), or nothing if one of them has no known width or there is no such range.
  template<typename... Fields>
  consteval std::optional<std::size_t> fixed_width(std::size_t begin, std::size_t end)
  {
    constexpr std::array<std::optional<std::size_t>, sizeof...(Fields)> widths{known_width<Fields>...};

    if (begin > end || end > widths.size())
      return std::nullopt;

    std::size_t total = 0;
    for (auto i = begin; i < end; ++i)
    {
      if (!widths[i])
        return std::nullopt;

      total += *widths[i];
    }

    return total;
  }

  //! A tuple without separators is as wide as its members together.
  template<typename... Fields>
  inline constexpr std::optional<std::size_t> known_width<tuple<size::implicit, split::implicit, Fields...>> = fixed_width<Fields...>(0, sizeof...(Fields));

  //! A list with a fixed count is as wide as its elements together.
  template<typename Element, std::size_t N>
  inline constexpr std::optional<std::size_t> known_width<list<Element, N, N, size::implicit, split::implicit>> = known_width<Element>.transform([](std::size_t width) { return N * width; });

  //! The terminal marker that can end a region of the frame: stop, or delimiter when there is no stop.
  template<typename T>
  inline constexpr std::size_t position_marker = position_stop<T> != npos ? position_stop<T> : position_delimiter<T>;

  //! Is the field at Index in the range of a length before it?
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
    //! Calculates suffix_width.
    template<std::size_t Index, typename... Fields>
    consteval std::optional<std::size_t> find_suffix_width()
    {
      using frame_type = frame<Fields...>;

      if constexpr (!is_open<std::tuple_element_t<Index, std::tuple<Fields...>>>)
        return 0;
      else if constexpr (is_covered<Index, frame_type>)
        return fixed_width<Fields...>(Index + 1, std::tuple_element_t<position_length<frame_type>, std::tuple<Fields...>>::to + 1);
      else
        return fixed_width<Fields...>(Index + 1, position_marker<frame_type>);
    }
  }

  //! The width that the field at Index leaves to those behind it in its region, or nothing if its end cannot be found.
  //! Only an open field leaves any: the others find their own end.
  template<std::size_t Index, typename T>
  inline constexpr std::optional<std::size_t> suffix_width = std::nullopt;

  //! Searches the region of a field in a frame.
  template<std::size_t Index, typename... Fields>
  inline constexpr std::optional<std::size_t> suffix_width<Index, frame<Fields...>> = detail::find_suffix_width<Index, Fields...>();

  //! The same for a member of a container. A separator ends every position.
  template<typename Split, std::size_t Index, typename... Fields>
  consteval std::optional<std::size_t> member_suffix_width()
  {
    if constexpr (is_split_policy_implicit<Split> && is_open<std::tuple_element_t<Index, std::tuple<Fields...>>>)
      return fixed_width<Fields...>(Index + 1, sizeof...(Fields));
    else
      return 0;
  }
}
