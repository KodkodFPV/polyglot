#pragma once

#include <type_traits>
#include <tuple>

#include <polyglot/schema/traits/identity.hpp>


namespace polyglot
{
  template<typename... Fields>
  struct Frame
  {
    static_assert(((traits::is_field<Fields> || traits::is_contents<Fields> || traits::is_framing<Fields>) && ...), "Frame: members must be Field, Contents, or framing fields");

    std::tuple<Fields...> fields;

    constexpr Frame(Fields... values)
      : fields(std::move(values)...)
    {

    }
  };
}
