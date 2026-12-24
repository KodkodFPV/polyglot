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

  // Not a part of is_size_policy: only an Enum has the cases that this policy needs.
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_matched = false;

  template<>
  inline constexpr bool is_size_policy_matched<size::Matched> = true;

  template<typename T>
  inline constexpr bool is_size_policy = is_size_policy_fixed<T>      ||
                                         is_size_policy_dynamic<T>    ||
                                         is_size_policy_terminated<T> ||
                                         is_size_policy_to_region_end<T>;
}
