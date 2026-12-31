#pragma once

#include <cstdint>
#include <string_view>

#include <elib/error.h>


namespace polyglot::err
{
  //! @addtogroup calls
  //! @{

  //! Why the encoder wrote no frame.
  enum class encoder : std::uint8_t
  {
    value_out_of_range = 1, //!< A given number does not fit the type of its field.
    invalid_count,          //!< A container is given too few or too many positions.
    invalid_size,           //!< The content of a container does not have its fixed size.
  };

  //! @}
}

namespace elib
{
  //! Gives elib the texts and the context of the errors in polyglot::err::encoder.
  template<>
  struct error_traits<polyglot::err::encoder>
  {
    static constexpr std::uint32_t context = 0x504C4745; // "PLGE"

    //! Returns a constant text. It is empty only for a number that is no ID.
    [[nodiscard]] static constexpr std::string_view message(polyglot::err::encoder value) noexcept
    {
      using enum polyglot::err::encoder;

      // Without a default, the compiler can report a missing ID.
      switch (value)
      {
        case value_out_of_range: return "given number out of range";
        case invalid_count:      return "invalid number of given positions";
        case invalid_size:       return "invalid size of given content";
      }

      return {};
    }
  };
}
