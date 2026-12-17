#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <span>
#include <optional>
#include <expected>
#include <functional>
#include <tuple>

#include <polyglot/error.hpp>
#include <polyglot/schema/traits/field.hpp>

#include "traits/identity.hpp"
#include "traits/position.hpp"

#include "frame.hpp"


namespace polyglot::schema
{
  template<typename Frame>
  class FrameData
  {
  public:
    explicit FrameData(const Frame& frame)
      : m_frame{frame}
    {

    }


    template<auto ID>
    std::span<const std::uint8_t> get_bytes() const
      requires (schema::traits::position_bytes<ID, Frame> != schema::traits::npos)
    {
      constexpr auto position = schema::traits::position_bytes<ID, Frame>;

      return *std::get<position>(m_frame.fields).bytes;
    }

    template<auto ID>
    decltype(auto) get_value() const
      requires (schema::traits::position_value<ID, Frame> != schema::traits::npos)
    {
      constexpr auto position = schema::traits::position_value<ID, Frame>;

      return (*std::get<position>(m_frame.fields).value);
    }

    template<auto ID>
    decltype(auto) get_enum() const
      requires (schema::traits::position_enum<ID, Frame> != schema::traits::npos)
    {
      return (*schema::traits::field_enum<ID>(m_frame).value);
    }

    std::expected<std::span<const std::uint8_t>, err::ID> get_bytes(std::size_t position) const
    {
      std::expected<std::span<const std::uint8_t>, err::ID> result = std::unexpected(err::ID::FieldInvalidIndex);
      std::size_t index = 0;

      auto read = [&](const auto& field) -> bool
      {
        if (index++ != position)
          return false;

        using Field = std::remove_cvref_t<decltype(field)>;

        if constexpr (schema::traits::is_bytes<Field>)
        {
          if (field.bytes)
            result = *field.bytes;
          else
            result = std::unexpected(err::ID::FieldNotReady);
        }

        return true;
      };

      std::apply([&](const auto&... fields) { return (read(fields) || ...); }, m_frame.fields);

      return result;
    }

    template<typename T>
    std::expected<std::reference_wrapper<const T>, err::ID> get_value(std::size_t position) const
    {
      std::expected<std::reference_wrapper<const T>, err::ID> result = std::unexpected(err::ID::FieldInvalidIndex);
      std::size_t index = 0;

      auto read = [&](const auto& field) -> bool
      {
        if (index++ != position)
          return false;

        using Field = std::remove_cvref_t<decltype(field)>;

        if constexpr (schema::traits::is_value<Field>)
        {
          using Value = typename std::remove_cvref_t<decltype(field.value)>::value_type;

          if constexpr (std::is_same_v<T, Value>)
          {
            if (field.value)
              result = std::cref(*field.value);
            else
              result = std::unexpected(err::ID::FieldNotReady);
          }
        }

        return true;
      };

      std::apply([&](const auto&... fields) { return (read(fields) || ...); }, m_frame.fields);

      return result;
    }

    template<typename T>
    std::expected<std::reference_wrapper<const T>, err::ID> get_enum(std::size_t position) const
    {
      std::expected<std::reference_wrapper<const T>, err::ID> result = std::unexpected(err::ID::FieldInvalidIndex);
      std::size_t index = 0;

      auto read = [&](const auto& field) -> bool
      {
        if (index++ != position)
          return false;

        using Field = std::remove_cvref_t<decltype(field)>;

        if constexpr (schema::traits::is_enum<Field>)
        {
          using Value = typename std::remove_cvref_t<decltype(field.value)>::value_type;

          if constexpr (std::is_same_v<T, Value>)
          {
            if (field.value)
              result = std::cref(*field.value);
            else
              result = std::unexpected(err::ID::FieldNotReady);
          }
        }

        return true;
      };

      std::apply([&](const auto&... fields) { return (read(fields) || ...); }, m_frame.fields);

      return result;
    }

  private:
    const Frame& m_frame;
  };
}
