#pragma once

#include <cstdint>
#include <string_view>

#include <elib/error.h>


namespace polyglot::err
{
  //! @addtogroup calls
  //! @{

  //! Why frame_data gave no text.
  enum class data : std::uint8_t
  {
    omitted = 1,             //!< The position is omitted, or the optional field is absent.
    output_buffer_too_small, //!< The output has no room for the text.
  };

  //! @}
}

namespace elib
{
  //! Gives elib the texts and the context of the errors in polyglot::err::data.
  template<>
  struct error_traits<polyglot::err::data>
  {
    static constexpr std::uint32_t context = 0x504C4756; // "PLGV"

    //! Returns a constant text. It is empty only for a number that is no ID.
    [[nodiscard]] static constexpr std::string_view message(polyglot::err::data value) noexcept
    {
      using enum polyglot::err::data;

      // Without a default, the compiler can report a missing ID.
      switch (value)
      {
        case omitted:                 return "omitted text";
        case output_buffer_too_small: return "output buffer too small for the text";
      }

      return {};
    }
  };
}

namespace polyglot
{
  //! @addtogroup calls
  //! @{

  //! The error type of every get() of a text.
  using data_error = elib::error<err::data>;

  //! @}
}
