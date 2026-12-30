#pragma once

#include <cstddef>
#include <type_traits>
#include <concepts>

#include <polyglot/schema/policy/size.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/split_policy.hpp>

#include <polyglot/schema/concepts.hpp>

#include "elements.hpp"


namespace polyglot
{
  //! @addtogroup containers
  //! @{

  namespace detail
  {
    //! Is the type a bytes, a value, an enumeration, a tuple, or a list?
    template<typename T>
    inline constexpr bool is_element = false;

    //! True for every bytes.
    template<typename Policy>
    inline constexpr bool is_element<bytes<Policy>> = true;

    //! True for every value.
    template<typename T, typename Policy, typename Codec>
    inline constexpr bool is_element<value<T, Policy, Codec>> = true;

    //! True for every enumeration.
    template<typename T, typename Policy, typename... Cases>
    inline constexpr bool is_element<enumeration<T, Policy, Cases...>> = true;
  }

  namespace concepts
  {
    //! Is the type a bytes, a value, an enumeration, a tuple, or a list?
    template<typename T>
    concept element = detail::is_element<T>;

    //! Is the type a split policy?
    template<typename T>
    concept split_policy = traits::is_split_policy<T>;
  }

  // Field container
  /**
   * Gives an element the ID that the application uses to read and to write it. It adds no bytes.
   *
   * `polyglot::field<1, polyglot::bytes<size::fixed<2>>>`
   *
   * @tparam Id       An integer or an enumerator. It is unique in its frame, tuple, or message, and a message must not reuse an ID of its frame.
   * @tparam Element  A bytes, a value, an enumeration, a tuple, or a list.
   */
  template<auto Id, concepts::element Element>
  struct field : Element
  {
    static constexpr auto id = Id;

    using element_type = Element;
  };
  // ===============

  namespace concepts
  {
    //! Is the type a polyglot::field?
    template<typename T>
    concept is_field = requires
    {
      typename T::element_type;
      requires std::same_as<T, field<T::id, typename T::element_type>>;
    };

    //! A list or a tuple, or a field with one.
    template<typename T>
    concept is_divided = requires { typename T::split_policy_type; };
  }

  // Optional field
  /**
   * Marks a field that a tuple may end before. The field then reads like an omitted one.
   *
   * `tuple<size::terminated<'\n'>, split::delimited<','>, channel, optional<name>>` reads `5,abc` and `5`.
   *
   * The marker is about the position and not about the value: between separators, every field can be omitted, also one without it.
   *
   * @tparam Field  A polyglot::field. It stands directly in a tuple with split::delimited, and only optional fields may follow it.
   */
  template<concepts::is_field Field>
  struct optional : Field
  {
    using field_type = Field;
  };
  // ==============

  namespace concepts
  {
    //! Is the type a polyglot::optional?
    template<typename T>
    concept is_optional = requires
    {
      typename T::field_type;
      requires std::same_as<T, optional<typename T::field_type>>;
    };

    //! A field of a tuple, with or without the marker optional.
    template<typename T>
    concept is_member = is_field<T> || is_optional<T>;
  }

  // List container
  /**
   * Repeats one element.
   *
   * `list<record, 0, 8, size::dynamic<1, u8>, split::implicit>` holds up to eight records behind the number of their bytes.
   *
   * @tparam Element      The repeated element. It has no ID.
   * @tparam MinNum       The smallest number of elements.
   * @tparam MaxNum       The largest number of elements. The decoder has storage for all of them.
   * @tparam SizePolicy   Where the list ends, see polyglot::size.
   * @tparam SplitPolicy  What stands between the elements, see polyglot::split.
   */
  template<concepts::element Element, std::size_t MinNum, std::size_t MaxNum, concepts::size_policy SizePolicy, concepts::split_policy SplitPolicy>
  struct list : size_policy<SizePolicy>
  {
    using split_policy_type = SplitPolicy;
    using element_type      = Element;

    static constexpr std::size_t min_num = MinNum;
    static constexpr std::size_t max_num = MaxNum;

    static_assert(MaxNum > 0, "list: MaxNum must be greater than zero");
    static_assert(MinNum <= MaxNum, "list: MinNum must not exceed MaxNum");
  };
  // ==============

  namespace detail
  {
    //! True for every list.
    template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
    inline constexpr bool is_element<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>> = true;
  }

  // Tuple container
  namespace detail
  {
    //! Are the IDs equal? Those of different types never are.
    template<auto First, auto Second>
    consteval bool is_same_id()
    {
      if constexpr (std::same_as<decltype(First), decltype(Second)>)
        return First == Second;
      else
        return false;
    }

    //! Do two members have the same ID?
    template<typename First, typename Second>
    consteval bool is_same_field_id()
    {
      if constexpr (concepts::is_member<First> && concepts::is_member<Second>)
        return is_same_id<First::id, Second::id>();
      else
        return false;
    }

    //! Do all IDs differ? Members without an ID, such as framing fields, never collide.
    template<typename... Fields>
    consteval bool has_unique_ids()
    {
      return ([]<typename Field>()
      {
        return (std::size_t{0} + ... + static_cast<std::size_t>(is_same_field_id<Field, Fields>())) <= 1;
      }.template operator()<Fields>() && ...);
    }
  }

  /**
   * Holds different fields in the order of the wire.
   *
   * `tuple<size::terminated<'\n'>, split::delimited<','>, name, code>` reads a line with a name and a code.
   *
   * @tparam SizePolicy   Where the tuple ends, see polyglot::size.
   * @tparam SplitPolicy  What stands between the fields, see polyglot::split.
   * @tparam Fields       polyglot::field, at least one. With separators, the last ones may be polyglot::optional.
   */
  template<concepts::size_policy SizePolicy, concepts::split_policy SplitPolicy, concepts::is_member... Fields>
  struct tuple : size_policy<SizePolicy>
  {
    using split_policy_type = SplitPolicy;

    static_assert(detail::has_unique_ids<Fields...>(), "tuple: field IDs must be unique");
    static_assert(sizeof...(Fields) > 0, "tuple: must contain at least one field");
  };
  // ===============

  namespace detail
  {
    //! True for every tuple.
    template<typename SizePolicy, typename SplitPolicy, typename... Fields>
    inline constexpr bool is_element<tuple<SizePolicy, SplitPolicy, Fields...>> = true;
  }

  //! @}
}
