#pragma once

#include <cstdint>
#include <cstddef>
#include <utility>
#include <span>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/check/wire_size.hpp>

#include <polyglot/schema/traits/size_policy.hpp>

#include "output.hpp"
#include "value.hpp"


namespace polyglot::detail
{
  // The width that is passed on to the content of an element behind a prefix, before a terminator, or in quotes.
  // The members of a container share it, and a codec with an encoded_size would otherwise write that many bytes. Other values end where they are complete.
  template<typename Element>
  consteval std::size_t inner_width(std::size_t width)
  {
    return concepts::is_divided<Element> || requires { Element::codec_type::encoded_size; } ? width : check::unbounded;
  }

  // Size policies
  // Each write_element() overload writes the content of an element, and around it what the size policy requires.
  // Width is the exact width of the whole element if the schema fixes it, or unbounded.
  // The write_content() overloads for containers are declared later and found through the output when the templates are instantiated.

  // Nothing stands around the content. Without named quotes, this includes a quotable element.
  template<std::size_t Width, typename SizePolicy, typename Element, typename... Values>
  void write_element(output& result, const SizePolicy&, const Element& element, Values&&... values)
  {
    static_assert(!traits::is_size_policy_quoted<SizePolicy>, "writer: a quoted element must name its quotes: set<Id, Quote>(value), or set<Id, Quote>() for a field that the message sets");

    write_content<Width>(result, element, std::forward<Values>(values)...);
  }

  template<std::size_t Width, std::size_t N, typename Element, typename... Values>
  void write_element(output& result, const size::fixed<N>&, const Element& element, Values&&... values)
  {
    const auto start = result.position();

    write_content<N>(result, element, std::forward<Values>(values)...);

    // The members of a container may take another size.
    if (result.position() - start != N)
      result.fail(err::id::field_invalid_size);
  }

  template<std::size_t Width, std::size_t N, typename Codec, typename Element, typename... Values>
  void write_element(output& result, const size::dynamic<N, Codec>&, const Element& element, Values&&... values)
  {
    const auto start = result.position();

    result.skip(N);
    write_content<inner_width<Element>(check::content_width<size::dynamic<N, Codec>>(Width))>(result, element, std::forward<Values>(values)...);
    result.patch(start, [&](std::span<std::uint8_t> prefix) { return size::dynamic<N, Codec>::encode(result.position() - start - N, prefix); });
  }

  template<std::size_t Width, auto... Bytes, typename Element, typename... Values>
  void write_element(output& result, const size::terminated<Bytes...>&, const Element& element, Values&&... values)
  {
    write_content<inner_width<Element>(check::content_width<size::terminated<Bytes...>>(Width))>(result, element, std::forward<Values>(values)...);
    result.copy(size::terminated<Bytes...>::terminator_sequence);
  }

  // Named quotes
  template<std::size_t Width, typename Open, typename Close, typename Escape, typename Element, typename... Values>
  void write_element(output& result, const size::quote<Open, Close, Escape>&, const Element& element, Values&&... values)
  {
    using quote_type = size::quote<Open, Close, Escape>;

    // Other quotes of the schema may need less room than these.
    constexpr auto markers = check::marker_width(quote_type::active);
    constexpr auto width = Width != check::unbounded && markers <= Width ? Width - markers : check::unbounded;

    result.copy(quote_type::open);
    const auto* outer = result.set_quote(&quote_type::active);
    write_content<inner_width<Element>(width)>(result, element, std::forward<Values>(values)...);
    result.set_quote(outer);
    result.copy(quote_type::close);
  }
  // =============
}
