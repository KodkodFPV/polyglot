#pragma once

#include <cstdint>
#include <string_view>

#include <elib/error.h>


namespace polyglot::err
{
  //! @addtogroup calls
  //! @{

  //! Why the decoder found no valid frame.
  enum class decoder : std::uint8_t
  {
    frame_not_ready = 1, //!< The frame is incomplete. More bytes may complete it.
    unknown_content,     //!< The header selects none of the messages that the frame lists.
    invalid_terminator,  //!< Other bytes, or none, stand in place of a terminator.
    invalid_separator,   //!< Other bytes stand in place of a separator.
    invalid_quote,       //!< An opening or closing marker is missing.
    invalid_count,       //!< A container has too few or too many positions.
    invalid_size,        //!< A field does not fit its known size, or does not use all of it.
  };

  //! @}
}

namespace elib
{
  //! Gives elib the texts and the context of the errors in polyglot::err::decoder.
  template<>
  struct error_traits<polyglot::err::decoder>
  {
    static constexpr std::uint32_t context = 0x504C4744; // "PLGD"

    //! Returns a constant text. It is empty only for a number that is no ID.
    [[nodiscard]] static constexpr std::string_view message(polyglot::err::decoder value) noexcept
    {
      using enum polyglot::err::decoder;

      // Without a default, the compiler can report a missing ID.
      switch (value)
      {
        case frame_not_ready:    return "incomplete frame";
        case unknown_content:    return "unknown message";
        case invalid_terminator: return "invalid terminator";
        case invalid_separator:  return "invalid separator";
        case invalid_quote:      return "missing opening or closing marker";
        case invalid_count:      return "invalid number of received positions";
        case invalid_size:       return "invalid size of received content";
      }

      return {};
    }
  };
}
