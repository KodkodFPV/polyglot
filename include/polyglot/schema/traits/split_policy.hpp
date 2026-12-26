#pragma once

#include <cstddef>

#include <polyglot/schema/policy/split.hpp>


namespace polyglot::traits
{
  template<typename SplitPolicy>
  inline constexpr bool is_split_policy_implicit = false;

  template<>
  inline constexpr bool is_split_policy_implicit<split::implicit> = true;

  template<typename SplitPolicy>
  inline constexpr bool is_split_policy_fixed = false;

  template<std::size_t N>
  inline constexpr bool is_split_policy_fixed<split::fixed<N>> = true;

  template<typename SplitPolicy>
  inline constexpr bool is_split_policy_delimited = false;

  template<auto... Bytes>
  inline constexpr bool is_split_policy_delimited<split::delimited<Bytes...>> = true;

  template<typename T>
  inline constexpr bool is_split_policy = is_split_policy_implicit<T> || is_split_policy_fixed<T> || is_split_policy_delimited<T>;
}
