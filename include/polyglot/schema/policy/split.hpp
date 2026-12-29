#pragma once

#include <cstdint>
#include <array>

#include <polyglot/schema/concepts.hpp>


//! What stands between the elements of a container.
namespace polyglot::split
{
  //! @addtogroup splits
  //! @{

  // Implicit split policy
  //! The elements follow one another directly.
  struct implicit {};
  // =====================

  // Delimited split policy
  /**
   * A separator stands between the elements. An empty position omits its element.
   *
   * `split::delimited<','>` divides `12,,34` into three positions.
   *
   * @tparam Bytes  The separator, at least one byte.
   */
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct delimited
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };
  // ======================

  //! @}
}
