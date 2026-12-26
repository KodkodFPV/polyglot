#pragma once

#include <tuple>

#include <polyglot/schema/traits/identity.hpp>


namespace polyglot
{
  template<typename... Fields>
  struct frame
  {
    using fields_type = std::tuple<Fields...>;

    static_assert(((traits::is_field<Fields> || traits::is_contents<Fields> || traits::is_framing<Fields>) && ...), "frame: members must be field, contents, or framing fields");
  };
}
