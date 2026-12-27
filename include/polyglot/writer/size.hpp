#pragma once

#include <cstdint>
#include <cstddef>
#include <utility>
#include <span>

#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/policy/size.hpp>

#include "output.hpp"
#include "value.hpp"


namespace polyglot::detail
{
  // Size policies
  // Each write_element() overload writes the content of an element, and around it what the size policy requires.
  // The write_content() overloads for containers are declared later and found through the output when the templates are instantiated.

  // Nothing stands around the content.
  template<typename SizePolicy, typename Element, typename... Values>
  void write_element(output& result, const SizePolicy&, const Element& element, Values&&... values)
  {
    write_content(result, element, std::forward<Values>(values)...);
  }

  template<std::size_t N, typename Codec, typename Element, typename... Values>
  void write_element(output& result, const size::dynamic<N, Codec>&, const Element& element, Values&&... values)
  {
    const auto start = result.position();

    result.skip(N);
    write_content(result, element, std::forward<Values>(values)...);
    result.patch(start, [&](std::span<std::uint8_t> prefix) { return size::dynamic<N, Codec>::encode(result.position() - start - N, prefix); });
  }

  template<auto... Bytes, typename Element, typename... Values>
  void write_element(output& result, const size::terminated<Bytes...>&, const Element& element, Values&&... values)
  {
    write_content(result, element, std::forward<Values>(values)...);
    result.write([](std::span<std::uint8_t> room) { return copy_bytes(size::terminated<Bytes...>::terminator_sequence, room); });
  }
  // =============
}
