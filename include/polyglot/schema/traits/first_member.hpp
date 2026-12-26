#pragma once

#include <cstddef>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include "size_policy.hpp"


namespace polyglot::traits
{
  namespace detail
  {
    template<typename T>
    struct first_member
    {
      using type = void;
    };

    template<typename SizePolicy, typename SplitPolicy, typename... Fields>
      requires (!is_size_policy_dynamic<SizePolicy> && !is_size_policy_quoted<SizePolicy>)
    struct first_member<tuple<SizePolicy, SplitPolicy, Fields...>>
    {
      using type = typename std::tuple_element_t<0, std::tuple<Fields...>>::element_type;
    };

    template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
      requires (!is_size_policy_dynamic<SizePolicy> && !is_size_policy_quoted<SizePolicy>)
    struct first_member<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>
    {
      using type = Element;
    };
  }

  // The member that starts at the first byte of a container, or void. A prefix or an enclosure stands before the members.
  template<typename T>
  using first_member = typename detail::first_member<T>::type;
}
