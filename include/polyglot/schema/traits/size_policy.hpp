#pragma once

#include <cstddef>

#include <polyglot/schema/size.hpp>


namespace polyglot::schema::traits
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
  inline constexpr bool is_size_policy_remaining = false;

  template<>
  inline constexpr bool is_size_policy_remaining<size::Remaining> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_shortest_match = false;

  template<>
  inline constexpr bool is_size_policy_shortest_match<size::ShortestMatch> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy_longest_match = false;

  template<>
  inline constexpr bool is_size_policy_longest_match<size::LongestMatch> = true;

  template<typename SizePolicy>
  inline constexpr bool is_size_policy = false;

  template<std::size_t N>
  inline constexpr bool is_size_policy<size::Fixed<N>> = true;

  template<std::size_t N, typename Codec>
  inline constexpr bool is_size_policy<size::Dynamic<N, Codec>> = true;

  template<auto... Bytes>
  inline constexpr bool is_size_policy<size::Terminated<Bytes...>> = true;

  template<>
  inline constexpr bool is_size_policy<size::Remaining> = true;

  template<>
  inline constexpr bool is_size_policy<size::ShortestMatch> = true;

  template<>
  inline constexpr bool is_size_policy<size::LongestMatch> = true;
}
