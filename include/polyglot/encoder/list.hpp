#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <ranges>
#include <string_view>
#include <functional>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>

#include "container.hpp"
#include "output.hpp"


namespace polyglot
{
  //! @addtogroup calls
  //! @{

  /**
   * The argument of a function that is given for a list. The function appends the elements through it.
   *
   * `[](polyglot::list_builder<names>& list) { list.append("home"); }`
   *
   * @tparam List  The list of the schema.
   */
  template<typename List>
  class list_builder
  {
  public:
    //! The encoder creates the builder where the list stands.
    explicit list_builder(detail::output& output)
      : m_output{output}
    {

    }

    list_builder(const list_builder&) = delete;
    list_builder& operator=(const list_builder&) = delete;

    /**
     * Writes one element behind the earlier ones.
     *
     * It reports no error. encoder::process() returns the first one, also for too few or too many elements.
     *
     * @tparam Quote  The quotes around the element, one of those in its size policy. Leave it out for an element without quotes.
     *
     * @param values  What polyglot::set takes: a value, the set of every member of a tuple, or the source of an inner list.
     */
    template<typename Quote = void, typename... Values>
      requires (sizeof...(Values) > 0)
    void append(Values&&... values)
    {
      ++m_count;

      // The list has too many elements, and the frame will not be used.
      if (m_count > List::max_num)
        return;

      if (m_count > 1)
        detail::write_separator<split_policy_type>(m_output);

      m_is_omitted = !detail::write_position<split_policy_type, typename List::element_type, Quote>(m_output, std::forward<Values>(values)...);
    }

    //! The number of appended elements, including omitted ones.
    std::size_t size() const
    {
      return m_count;
    }

    //! Can the list end here? Empty content has no positions, so a single element must not be omitted.
    bool is_valid() const
    {
      return m_count >= List::min_num && m_count <= List::max_num && !(m_count == 1 && m_is_omitted);
    }

  private:
    using split_policy_type = typename List::split_policy_type;

  private:
    detail::output& m_output;
    std::size_t     m_count      = 0;
    bool            m_is_omitted = false; // The last element
  };

  namespace detail
  {
    //! Writes the elements of a list from a range, or from a function that appends them.
    template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy, typename Source>
    void write_content(output& result, const list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>&, Source&& source)
    {
      using builder_type = list_builder<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>;

      builder_type builder{result};
      if constexpr (std::invocable<Source&, builder_type&>)
        static_cast<void>(std::invoke(source, builder));
      else
      {
        static_assert(std::ranges::input_range<Source>, "encoder: a list takes a range, or a function that accepts its list_builder");
        static_assert(!(std::is_array_v<std::remove_reference_t<Source>> && std::convertible_to<Source, std::string_view>), "encoder: a string literal is no list, because it ends with a zero");

        for (auto&& element : source)
        {
          builder.append(std::forward<decltype(element)>(element));

          // One element too many is enough to know that the range does not fit.
          if (builder.size() > MaxNum)
            break;
        }
      }

      if (!builder.is_valid())
        result.fail(err::id::container_invalid_count);
    }
  }

  //! @}
}
