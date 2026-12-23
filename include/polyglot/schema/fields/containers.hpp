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
    inline constexpr bool is_element<Bytes<Policy>> = true;

    template<typename T, typename Policy, typename Codec>
    inline constexpr bool is_element<Value<T, Policy, Codec>> = true;

    template<typename T, typename Policy, typename... Cases>
    inline constexpr bool is_element<Enum<T, Policy, Cases...>> = true;
  }

  namespace concepts
  {
    template<typename T>
    concept Element = detail::is_element<T>;

    template<typename T>
    concept SplitPolicy = traits::is_split_policy<T>;
  }

  // Field container
  template<auto ID, concepts::Element Element>
  struct Field : Element
  {
    static constexpr auto id = ID;

    using ElementT = Element;
  };
  // ===============

  namespace concepts
  {
    template<typename T>
    concept IsField = requires
    {
      typename T::ElementT;
      requires std::same_as<T, Field<T::id, typename T::ElementT>>;
    };
  }

  // List container
  template<concepts::Element Element, std::size_t MinNum, std::size_t MaxNum, concepts::SizePolicy SizePolicy, concepts::SplitPolicy SplitPolicy>
  struct List : Size<SizePolicy>
  {
    using SplitPolicyT = SplitPolicy;
    using ElementT     = Element;
    using Storage      = std::array<Element, MaxNum>;

    static constexpr std::size_t min_num = MinNum;
    static constexpr std::size_t max_num = MaxNum;

    [[no_unique_address]] SplitPolicy split_policy{};

    Storage     elements{};
    std::size_t count = 0;

    static_assert(MaxNum > 0, "List: MaxNum must be greater than zero");
    static_assert(MinNum <= MaxNum, "List: MinNum must not exceed MaxNum");
  };
  // ==============

  namespace detail
  {
    template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
    inline constexpr bool is_element<List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>> = true;
  }

  // Tuple container
  namespace detail
  {
    template<auto First, auto Second>
    consteval bool same_id()
    {
      if constexpr (std::same_as<decltype(First), decltype(Second)>)
        return First == Second;
      else
        return false;
    }

    template<typename First, typename Second>
    consteval bool same_field_id()
    {
      if constexpr (concepts::IsField<First> && concepts::IsField<Second>)
        return same_id<First::id, Second::id>();
      else
        return false;
    }

    // Members without an ID, such as framing fields, never collide.
    template<typename... Fields>
    consteval bool unique_ids()
    {
      return ([]<typename Field>()
      {
        return (std::size_t{0} + ... + static_cast<std::size_t>(same_field_id<Field, Fields>())) <= 1;
      }.template operator()<Fields>() && ...);
    }
  }

  template<concepts::SizePolicy SizePolicy, concepts::SplitPolicy SplitPolicy, concepts::IsField... Fields>
  struct Tuple : Size<SizePolicy>
  {
    using SplitPolicyT = SplitPolicy;
    using Storage      = std::tuple<Fields...>;

    [[no_unique_address]] SplitPolicy split_policy{};

    Storage elements{};

    static_assert(detail::unique_ids<Fields...>(), "Tuple: field IDs must be unique");
    static_assert(sizeof...(Fields) > 0, "Tuple: must contain at least one field");
  };
  // ===============

  namespace detail
  {
    template<typename SizePolicy, typename SplitPolicy, typename... Fields>
    inline constexpr bool is_element<Tuple<SizePolicy, SplitPolicy, Fields...>> = true;
  }
}
