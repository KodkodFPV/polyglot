#pragma once

#include <tuple>

#include <polyglot/schema/traits/identity.hpp>


namespace polyglot
{
  //! @addtogroup schema
  //! @{

  /**
   * Describes a frame: its members in the order of the wire.
   *
   * `polyglot::frame<polyglot::start<0x02>, polyglot::field<1, payload>, polyglot::stop<0x03>>`
   *
   * @tparam Fields  polyglot::field, at most one polyglot::contents, and at most one of each framing field.
   */
  template<typename... Fields>
  struct frame
  {
    using fields_type = std::tuple<Fields...>;

    static_assert(((traits::is_field<Fields> || traits::is_contents<Fields> || traits::is_framing<Fields>) && ...), "frame: members must be field, contents, or framing fields");
  };

  //! @}
}
