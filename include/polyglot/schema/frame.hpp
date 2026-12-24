#pragma once

#include <type_traits>
#include <tuple>

#include <polyglot/schema/traits/identity.hpp>


namespace polyglot
{
  template<typename... Fields>
  struct frame
  {
    static_assert(((traits::is_field<Fields> || traits::is_contents<Fields> || traits::is_framing<Fields>) && ...), "frame: members must be field, contents, or framing fields");

    std::tuple<Fields...> fields;

    constexpr frame(Fields... values)
      : fields(std::move(values)...)
    {

    }
  };
}
