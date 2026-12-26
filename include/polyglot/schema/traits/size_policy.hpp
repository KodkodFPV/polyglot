#pragma once

#include <cstddef>

#include <polyglot/schema/policy/size.hpp>


namespace polyglot::traits
{
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_fixed = false;

  template<std::size_t N>
  inline constexpr bool is_size_policy_fixed<size::fixed<N>> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_dynamic = false;

  template<std::size_t N, typename Codec>
  inline constexpr bool is_size_policy_dynamic<size::dynamic<N, Codec>> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_terminated = false;

  template<auto... Bytes>
  inline constexpr bool is_size_policy_terminated<size::terminated<Bytes...>> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_to_region_end = false;

  template<>
  inline constexpr bool is_size_policy_to_region_end<size::to_region_end> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_quoted = false;

  template<typename... Quotes>
  inline constexpr bool is_size_policy_quoted<size::quoted<Quotes...>> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_quotable = false;

  template<typename... Quotes>
  inline constexpr bool is_size_policy_quotable<size::quotable<Quotes...>> = true;

  // Does the end of the element depend on its surroundings?
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_open_ended = is_size_policy_to_region_end<SizePolicy> || is_size_policy_quotable<SizePolicy>;

  // Not a part of is_size_policy: only an enumeration has the cases that this policy needs.
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_matched = false;

  template<>
  inline constexpr bool is_size_policy_matched<size::matched> = true;

  template<typename T>
  inline constexpr bool is_size_policy = is_size_policy_fixed<T>      ||
                                         is_size_policy_dynamic<T>    ||
                                         is_size_policy_terminated<T> ||
                                         is_size_policy_quoted<T>     ||
                                         is_size_policy_open_ended<T>;
}
