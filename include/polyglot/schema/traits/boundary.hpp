#pragma once

#include <cstddef>
#include <tuple>

#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/wire_size.hpp>


namespace polyglot::traits
{
  // The terminal marker that can end a root region: stop, or delimiter when there is no stop.
  template<typename T>
  inline constexpr std::size_t position_marker = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_marker<frame<Fields...>> = position_stop<frame<Fields...>> != npos ? position_stop<frame<Fields...>> : position_delimiter<frame<Fields...>>;

  // Does the end of a frame field depend on what follows it? For contents, it does if one of its messages holds such a field.
  template<typename T>
  inline constexpr bool is_open_ended = is_size_policy_open_ended<typename T::size_policy_type>;

  template<typename MatchPolicy, typename... Fields>
  inline constexpr bool is_open_ended<content<MatchPolicy, Fields...>> = (is_open_ended<Fields> || ...);

  template<typename... Messages>
  inline constexpr bool is_open_ended<contents<Messages...>> = (is_open_ended<Messages> || ...);

  // How the region of a root field ends, as far as the schema establishes it.
  struct boundary
  {
    std::size_t end_field = npos; // The length or marker that supplies the end; npos when the field ends itself.
    std::size_t reserved  = 0;    // Wire bytes before that end that belong to the following fields.
  };

  namespace detail
  {
    // One past the last field of a preceding length range that covers the field at Index, or npos.
    template<std::size_t Index, typename... Fields>
    consteval std::size_t find_length_end()
    {
      constexpr auto length = position_length<frame<Fields...>>;

      if constexpr (length != npos && length < Index)
      {
        using length_type = std::tuple_element_t<length, std::tuple<Fields...>>;

        if (length_type::from <= Index && Index <= length_type::to)
          return length_type::to + 1;
      }

      return npos;
    }

    template<std::size_t Index, typename... Fields>
    consteval boundary find_boundary()
    {
      constexpr auto length = position_length<frame<Fields...>>;
      constexpr auto marker = position_marker<frame<Fields...>>;
      constexpr auto length_end = find_length_end<Index, Fields...>();

      // Other fields find their own end; a covering length only limits it.
      if constexpr (!is_open_ended<std::tuple_element_t<Index, std::tuple<Fields...>>>)
        return {length_end != npos ? length : npos, 0};

      // An open-ended field takes its end from the covering length, then from the marker. The fields before that end
      // must have a known size, which is never the case for an npos end.
      if (const auto following = measure_fields<Fields...>(Index + 1, length_end); following.exact)
        return {length, following.minimum};

      if (const auto following = measure_fields<Fields...>(Index + 1, marker); following.exact)
        return {marker, following.minimum};

      return {};
    }
  }

  template<std::size_t Index, typename T>
  inline constexpr boundary field_boundary{};

  template<std::size_t Index, typename... Fields>
  inline constexpr boundary field_boundary<Index, frame<Fields...>> = detail::find_boundary<Index, Fields...>();
}
