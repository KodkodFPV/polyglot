#pragma once

#include <elib/error.h>

#include <polyglot/codec/error.hpp>
#include <polyglot/schema/error.hpp>
#include <polyglot/decoder/error.hpp>
#include <polyglot/encoder/error.hpp>
#include <polyglot/frame_data/error.hpp>


//! The errors of each module. The error file beside the code of a module lists them.
namespace polyglot::err
{
}

namespace polyglot
{
  //! @addtogroup calls
  //! @{

  //! The error type of a call in which several modules can fail. It holds the number, the text, and the context of an error, and every error of a module converts to it.
  using error = elib::error_code_ext;

  //! @}
}
