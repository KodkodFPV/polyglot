#pragma once

#include <cstdint>
#include <cstddef>
#include <utility>
#include <span>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/traits/size_policy.hpp>

#include "output.hpp"


namespace polyglot::detail
{
  // Size policies
  // Each write_element() overload writes the content of an element, and around it what the size policy requires.
  // The write_content() overloads are declared later and found through the output when the templates are instantiated.

  //! Nothing stands around the content. Without named quotes, this includes a quotable element.
  template<typename SizePolicy, typename Element, typename... Values>
  void write_element(output& result, const SizePolicy&, const Element& element, Values&&... values)
  {
    static_assert(!traits::is_size_policy_quoted<SizePolicy>, "encoder: a quoted element must name its quotes: set<Id, Quote>(value), or set<Id, Quote>() for a field that the message sets");

    write_content(result, element, std::forward<Values>(values)...);
  }

  //! The content must fill the size exactly.
  template<std::size_t N, typename Element, typename... Values>
  void write_element(output& result, const size::fixed<N>&, const Element& element, Values&&... values)
  {
    const auto start = result.position();

    write_content(result, element, std::forward<Values>(values)...);

    // The members of a container may take another size.
    if (result.position() - start != N)
      result.fail(err::id::field_invalid_size);
  }

  //! The prefix is written last, when the size of the content is known.
  template<std::size_t N, typename Codec, typename Element, typename... Values>
  void write_element(output& result, const size::dynamic<N, Codec>&, const Element& element, Values&&... values)
  {
    const auto start = result.position();

    result.skip(N);
    write_content(result, element, std::forward<Values>(values)...);
    result.patch(start, [&](std::span<std::uint8_t> prefix) { return size::dynamic<N, Codec>::encode(result.position() - start - N, prefix); });
  }

  //! The terminator stands behind the content.
  template<auto... Bytes, typename Element, typename... Values>
  void write_element(output& result, const size::terminated<Bytes...>&, const Element& element, Values&&... values)
  {
    write_content(result, element, std::forward<Values>(values)...);
    result.copy(size::terminated<Bytes...>::terminator_sequence);
  }

  // Named quotes
  //! The markers of the quotes stand around the content.
  template<typename Open, typename Close, typename Escape, typename Element, typename... Values>
  void write_element(output& result, const size::quote<Open, Close, Escape>&, const Element& element, Values&&... values)
  {
    using quote_type = size::quote<Open, Close, Escape>;

    result.copy(quote_type::open);
    const auto* outer = result.set_quote(&quote_type::active);
    write_content(result, element, std::forward<Values>(values)...);
    result.set_quote(outer);
    result.copy(quote_type::close);
  }
  // =============
}
