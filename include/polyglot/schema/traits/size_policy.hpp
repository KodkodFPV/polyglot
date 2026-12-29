#pragma once

#include <cstddef>

#include <polyglot/schema/policy/size.hpp>


namespace polyglot::traits
{
  //! Is the type a size::fixed?
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_fixed = false;

  //! True for every size::fixed.
  template<std::size_t N>
  inline constexpr bool is_size_policy_fixed<size::fixed<N>> = true;

  //! Is the type a size::dynamic?
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_dynamic = false;

  //! True for every size::dynamic.
  template<std::size_t N, typename Codec>
  inline constexpr bool is_size_policy_dynamic<size::dynamic<N, Codec>> = true;

  //! Is the type a size::terminated?
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_terminated = false;

  //! True for every size::terminated.
  template<auto... Bytes>
  inline constexpr bool is_size_policy_terminated<size::terminated<Bytes...>> = true;

  //! Is the type size::implicit?
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_implicit = false;

  //! True for size::implicit.
  template<>
  inline constexpr bool is_size_policy_implicit<size::implicit> = true;

  //! Is the type a size::quoted?
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_quoted = false;

  //! True for every size::quoted.
  template<typename... Quotes>
  inline constexpr bool is_size_policy_quoted<size::quoted<Quotes...>> = true;

  //! Is the type a size::quotable?
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_quotable = false;

  //! True for every size::quotable.
  template<typename... Quotes>
  inline constexpr bool is_size_policy_quotable<size::quotable<Quotes...>> = true;

  //! Does the end of the element depend on its surroundings?
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_open_ended = is_size_policy_implicit<SizePolicy> || is_size_policy_quotable<SizePolicy>;

  //! Not a part of is_size_policy: only an enumeration has the cases that this policy needs.
  template<typename SizePolicy>
  inline constexpr bool is_size_policy_matched = false;

  //! True for size::matched.
  template<>
  inline constexpr bool is_size_policy_matched<size::matched> = true;

  //! Is the type a size policy that every element accepts?
  template<typename T>
  inline constexpr bool is_size_policy = is_size_policy_fixed<T>      ||
                                         is_size_policy_dynamic<T>    ||
                                         is_size_policy_terminated<T> ||
                                         is_size_policy_quoted<T>     ||
                                         is_size_policy_open_ended<T>;
}
