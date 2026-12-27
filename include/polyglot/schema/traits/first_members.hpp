#pragma once

#include <cstddef>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/policy/size.hpp>

#include "size_policy.hpp"
#include "split_policy.hpp"


namespace polyglot::traits
{
  // An empty case occupies no bytes, so the next member starts in its place.
  template<typename T>
  inline constexpr bool has_empty_case = false;

  template<typename T, typename... Cases>
  inline constexpr bool has_empty_case<enumeration<T, size::matched, Cases...>> = (Cases::sequence.empty() || ...);

  namespace detail
  {
    template<typename SplitPolicy, typename First, typename... Rest>
    consteval auto find_first_members()
    {
      if constexpr (sizeof...(Rest) > 0 && is_split_policy_implicit<SplitPolicy> && has_empty_case<First>)
        return std::tuple_cat(std::tuple<First>{}, find_first_members<SplitPolicy, Rest...>());
      else
        return std::tuple<First>{};
    }

    template<typename T>
    struct first_members
    {
      using type = std::tuple<>;
    };

    template<typename SizePolicy, typename SplitPolicy, typename... Fields>
      requires (!is_size_policy_dynamic<SizePolicy> && !is_size_policy_quoted<SizePolicy>)
    struct first_members<tuple<SizePolicy, SplitPolicy, Fields...>>
    {
      using type = decltype(find_first_members<SplitPolicy, typename Fields::element_type...>());
    };

    template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
      requires (!is_size_policy_dynamic<SizePolicy> && !is_size_policy_quoted<SizePolicy>)
    struct first_members<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>
    {
      using type = std::tuple<Element>;
    };
  }

  // The members that can start at the first byte of a container, as a tuple. A prefix or an enclosure stands before the members.
  template<typename T>
  using first_members = typename detail::first_members<T>::type;
}
