#pragma once

#include <cstddef>

#include <polyglot/schema/policy/size.hpp>


namespace polyglot::traits
{
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_fixed = false;

  template<std::size_t N>
  inline constexpr bool is_size_policy_fixed<size::Fixed<N>> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_dynamic = false;

  template<std::size_t N, typename Codec>
  inline constexpr bool is_size_policy_dynamic<size::Dynamic<N, Codec>> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_terminated = false;

  template<auto... Bytes>
  inline constexpr bool is_size_policy_terminated<size::Terminated<Bytes...>> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_to_region_end = false;

  template<>
  inline constexpr bool is_size_policy_to_region_end<size::ToRegionEnd> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_shortest_match = false;

  template<>
  inline constexpr bool is_size_policy_shortest_match<size::ShortestMatch> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_longest_match = false;

  template<>
  inline constexpr bool is_size_policy_longest_match<size::LongestMatch> = true;

  template<typename T>
  inline constexpr bool is_size_policy = is_size_policy_fixed<T>          ||
                                         is_size_policy_dynamic<T>        ||
                                         is_size_policy_terminated<T>     ||
                                         is_size_policy_to_region_end<T>  ||
                                         is_size_policy_shortest_match<T> ||
                                         is_size_policy_longest_match<T>;

  template<typename T>
  inline constexpr bool is_size_explicit_policy = is_size_policy_fixed<T>      ||
                                                  is_size_policy_dynamic<T>    ||
                                                  is_size_policy_terminated<T> ||
                                                  is_size_policy_to_region_end<T>;

  template<typename T>
  inline constexpr bool is_size_match_policy = is_size_policy_shortest_match<T> ||
                                               is_size_policy_longest_match<T>;
}
