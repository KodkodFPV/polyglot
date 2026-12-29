#pragma once

#include <polyglot/schema/policy/split.hpp>


namespace polyglot::traits
{
  //! Is the type split::implicit?
  template<typename SplitPolicy>
  inline constexpr bool is_split_policy_implicit = false;

  //! True for split::implicit.
  template<>
  inline constexpr bool is_split_policy_implicit<split::implicit> = true;

  //! Is the type a split::delimited?
  template<typename SplitPolicy>
  inline constexpr bool is_split_policy_delimited = false;

  //! True for every split::delimited.
  template<auto... Bytes>
  inline constexpr bool is_split_policy_delimited<split::delimited<Bytes...>> = true;

  //! Is the type a split policy?
  template<typename T>
  inline constexpr bool is_split_policy = is_split_policy_implicit<T> || is_split_policy_delimited<T>;
}
