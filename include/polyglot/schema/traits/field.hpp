#pragma once

#include <cstddef>
#include <tuple>

#include <polyglot/schema/fields.hpp>
#include <polyglot/schema/frame.hpp>

#include "identity.hpp"
#include "position.hpp"


namespace polyglot::schema::traits
{
  template<typename... Fields>
  constexpr decltype(auto) field_start(const Frame<Fields...>& frame)
    requires ((is_start<Fields> || ...))
  {
    return std::get<position_start<Frame<Fields...>>>(frame.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) field_stop(const Frame<Fields...>& frame)
    requires ((is_stop<Fields> || ...))
  {
    return std::get<position_stop<Frame<Fields...>>>(frame.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) field_delimiter(const Frame<Fields...>& frame)
    requires ((is_delimiter<Fields> || ...))
  {
    return std::get<position_delimiter<Frame<Fields...>>>(frame.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) field_length(const Frame<Fields...>& frame)
    requires ((is_length_field<Fields> || ...))
  {
    return std::get<position_length<Frame<Fields...>>>(frame.fields);
  }

  template<typename... Fields>
  constexpr decltype(auto) field_checksum(const Frame<Fields...>& frame)
    requires ((is_checksum<Fields> || ...))
  {
    return std::get<position_checksum<Frame<Fields...>>>(frame.fields);
  }

  template<auto ID, typename... Fields>
  constexpr decltype(auto) field_bytes(const Frame<Fields...>& frame)
    requires ((is_bytes_id<ID, Fields> || ...))
  {
    return std::get<position_bytes<ID, Frame<Fields...>>>(frame.fields);
  }

  template<auto ID, typename... Fields>
  constexpr decltype(auto) field_value(const Frame<Fields...>& frame)
    requires ((is_value_id<ID, Fields> || ...))
  {
    return std::get<position_value<ID, Frame<Fields...>>>(frame.fields);
  }

  template<auto ID, typename... Fields>
  constexpr decltype(auto) field_enum(const Frame<Fields...>& frame)
    requires ((is_enum_id<ID, Fields> || ...))
  {
    return std::get<position_enum<ID, Frame<Fields...>>>(frame.fields);
  }
}
