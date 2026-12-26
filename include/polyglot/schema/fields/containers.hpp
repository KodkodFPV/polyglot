#pragma once

#include <cstddef>
#include <type_traits>
#include <concepts>
#include <array>
#include <tuple>

#include <polyglot/schema/policy/size.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/split_policy.hpp>

#include <polyglot/schema/concepts.hpp>

#include "elements.hpp"


namespace polyglot
{
  namespace detail
  {
    template<typename T>
    inline constexpr bool is_element = false;

    template<typename Policy>
    inline constexpr bool is_element<bytes<Policy>> = true;

    template<typename T, typename Policy, typename Codec>
    inline constexpr bool is_element<value<T, Policy, Codec>> = true;

    template<typename T, typename Policy, typename... Cases>
    inline constexpr bool is_element<enumeration<T, Policy, Cases...>> = true;
  }

  namespace concepts
  {
    template<typename T>
    concept element = detail::is_element<T>;

    template<typename T>
    concept split_policy = traits::is_split_policy<T>;
  }

  // Field container
  template<auto Id, concepts::element Element>
  struct field : Element
  {
    static constexpr auto id = Id;

    using element_type = Element;
  };
  // ===============

  namespace concepts
  {
    template<typename T>
    concept is_field = requires
    {
      typename T::element_type;
      requires std::same_as<T, field<T::id, typename T::element_type>>;
    };

    // A list or a tuple, or a field with one.
    template<typename T>
    concept is_divided = requires { typename T::split_policy_type; };
  }

  // List container
  template<concepts::element Element, std::size_t MinNum, std::size_t MaxNum, concepts::size_policy SizePolicy, concepts::split_policy SplitPolicy>
  struct list : size_policy<SizePolicy>
  {
    using split_policy_type = SplitPolicy;
    using element_type      = Element;
    using storage_type      = std::array<Element, MaxNum>;

    static constexpr std::size_t min_num = MinNum;
    static constexpr std::size_t max_num = MaxNum;

    [[no_unique_address]] SplitPolicy split_policy{};

    storage_type elements{};
    std::size_t  count = 0;

    static_assert(MaxNum > 0, "list: MaxNum must be greater than zero");
    static_assert(MinNum <= MaxNum, "list: MinNum must not exceed MaxNum");
  };
  // ==============

  namespace detail
  {
    template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
    inline constexpr bool is_element<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>> = true;
  }

  // Tuple container
  namespace detail
  {
    template<auto First, auto Second>
    consteval bool is_same_id()
    {
      if constexpr (std::same_as<decltype(First), decltype(Second)>)
        return First == Second;
      else
        return false;
    }

    template<typename First, typename Second>
    consteval bool is_same_field_id()
    {
      if constexpr (concepts::is_field<First> && concepts::is_field<Second>)
        return is_same_id<First::id, Second::id>();
      else
        return false;
    }

    // Members without an ID, such as framing fields, never collide.
    template<typename... Fields>
    consteval bool has_unique_ids()
    {
      return ([]<typename Field>()
      {
        return (std::size_t{0} + ... + static_cast<std::size_t>(is_same_field_id<Field, Fields>())) <= 1;
      }.template operator()<Fields>() && ...);
    }
  }

  template<concepts::size_policy SizePolicy, concepts::split_policy SplitPolicy, concepts::is_field... Fields>
  struct tuple : size_policy<SizePolicy>
  {
    using split_policy_type = SplitPolicy;
    using storage_type      = std::tuple<Fields...>;

    [[no_unique_address]] SplitPolicy split_policy{};

    storage_type elements{};

    static_assert(detail::has_unique_ids<Fields...>(), "tuple: field IDs must be unique");
    static_assert(sizeof...(Fields) > 0, "tuple: must contain at least one field");
  };
  // ===============

  namespace detail
  {
    template<typename SizePolicy, typename SplitPolicy, typename... Fields>
    inline constexpr bool is_element<tuple<SizePolicy, SplitPolicy, Fields...>> = true;
  }
}
