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

  template<typename SplitPolicy>
  inline constexpr bool is_split_policy_quoted = false;

  template<typename SplitPolicy, typename... Quotes>
  inline constexpr bool is_split_policy_quoted<split::quoted<SplitPolicy, Quotes...>> = true;

  template<typename T>
  inline constexpr bool is_split_policy = is_split_policy_implicit<T> || is_split_policy_fixed<T> || is_split_policy_delimited<T> || is_split_policy_quoted<T>;

  // Is the content of the container cut out before its elements are parsed?
  template<typename SplitPolicy>
  inline constexpr bool cuts_content = is_split_policy_delimited<SplitPolicy> || is_split_policy_quoted<SplitPolicy>;

  template<typename SplitPolicy>
  struct unquoted_split_policy { using type = SplitPolicy; };

  template<typename SplitPolicy, typename... Quotes>
  struct unquoted_split_policy<split::quoted<SplitPolicy, Quotes...>> { using type = SplitPolicy; };

  template<typename SplitPolicy>
  using unquoted_split_policy_t = typename unquoted_split_policy<SplitPolicy>::type;
}
