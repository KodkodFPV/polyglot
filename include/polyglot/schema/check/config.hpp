#pragma once

#include <optional>

#include <polyglot/error.hpp>
#include <polyglot/schema/frame.hpp>


namespace polyglot::check
{
  template<typename... Fields>
  constexpr std::optional<err::ID> validate_config(const Frame<Fields...>&)
  {
    return std::nullopt;
  }
}
