
#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <ranges>
#include <array>
#include <span>
#include <optional>
#include <expected>
#include <functional>
#include <tuple>

#include "error.hpp"

#include "schema/fields/containers.hpp"
#include "schema/fields/elements.hpp"
#include "schema/fields/framing.hpp"
#include "schema/check/structure.hpp"
#include "schema/check/config.hpp"
#include "schema/traits/size_policy.hpp"
#include "schema/traits/position.hpp"
#include "schema/traits/field.hpp"
#include "schema/traits/range.hpp"
#include "schema/frame_data.hpp"


namespace polyglot
{
  template<typename Frame, typename Callback>
  class Parser
  {
  public:
    using ByteView = std::span<const std::uint8_t>;

    static_assert(std::is_invocable_r_v<void, Callback&, const FrameData<Frame>&>, "Parser: expected callback signature: void(const polyglot::FrameData<Frame>&)");

  public:
    explicit Parser(Frame frame, Callback callback)
      : m_error{}
      , m_frame{std::move(frame)}
      , m_data{m_frame}
      , m_callback{std::move(callback)}
      , m_cursor_field{}
      , m_cursor_data{}
    {
      check::validate_structure(std::type_identity<Frame>{});
      m_error = check::validate_config(m_frame);
    }

    Parser(const Parser&) = delete;
    Parser& operator=(const Parser&) = delete;

    Parser(Parser&&) = delete;
    Parser& operator=(Parser&&) = delete;

    bool ok() const noexcept { return !m_error.has_value(); }
    std::optional<err::ID> error() const noexcept { return m_error; }

    std::expected<std::size_t, err::ID> process(ByteView data)
    {
      auto fail = [&](err::ID error) -> std::expected<std::size_t, err::ID>
      {
        if (error != err::ID::FrameNotReady)
        {
          m_cursor_field = 0;
          m_cursor_data = 0;
        }

        return std::unexpected(error);
      };

      std::size_t index = 0;
      std::optional<err::ID> error;

      auto process_next = [&](auto& field) -> bool
      {
        if (index++ < m_cursor_field)
          return true;

        auto consumed = process_field(data.subspan(m_cursor_data), field);
        if (!consumed)
        {
          error = consumed.error();
          return false;
        }

        m_cursor_data += *consumed;
        ++m_cursor_field;

        return true;
      };

      const bool success = std::apply([&](auto&... fields) { return (process_next(fields) && ...); }, m_frame.fields);
      if (!success)
        return fail(*error);

      if constexpr (traits::position_length<Frame> != traits::npos)
      {
        if (error = validate_length())
          return fail(*error);
      }

      if constexpr (traits::position_checksum<Frame> != traits::npos)
      {
        if (error = validate_checksum(data))
          return fail(*error);
      }

      if (m_cursor_data == 0)
        return fail(err::ID::FrameInvalidSize);

      const auto consumed = m_cursor_data;

      m_cursor_field = 0;
      m_cursor_data = 0;

      std::invoke(m_callback, std::as_const(m_data));

      return consumed;
    }

  private:
    std::optional<err::ID> m_error;

    Frame                    m_frame;
    FrameData<Frame> m_data;
    Callback                 m_callback;

    std::size_t m_cursor_field;
    std::size_t m_cursor_data;

  private:
    template<std::size_t From, std::size_t To, std::size_t Excluded = traits::npos>
    constexpr std::expected<std::size_t, err::ID> sum_field_sizes() const
    {
      using Fields = decltype(std::declval<Frame>().fields);
      static constexpr std::size_t FrameElementsNum = std::tuple_size_v<Fields>;

      static_assert(From <= To && To < FrameElementsNum, "Parser: field range must be within the Frame");
      static_assert(Excluded == traits::npos || (From <= Excluded && Excluded <= To), "Parser: excluded field must be within the range");

      using Fields = decltype(std::declval<Frame>().fields);

      constexpr auto fixed_bytes = []<std::size_t... I>(std::index_sequence<I...>)
      {
        return (std::size_t{0} + ... +
        ([] {
          using Field = std::tuple_element_t<From + I, Fields>;

          if constexpr (From + I == Excluded || !traits::is_size_policy_fixed<typename Field::SizePolicyT>)
            return std::size_t{0};
          else
          {
            using SizePolicy = typename Field::SizePolicyT;

            return SizePolicy::size;
          }
        }()));
      }(std::make_index_sequence<To - From + 1>{});

      constexpr auto dynamic_indexes = []<std::size_t... I>(std::index_sequence<I...>)
      {
        constexpr std::size_t count = (std::size_t{0} + ... + static_cast<std::size_t>(From + I != Excluded && !traits::is_size_policy_fixed<typename std::tuple_element_t<From + I, Fields>::SizePolicyT>));

        std::array<std::size_t, count> indexes{};
        std::size_t next = 0;

        (([&] {
          if constexpr (From + I != Excluded && !traits::is_size_policy_fixed<typename std::tuple_element_t<From + I, Fields>::SizePolicyT>)
            indexes[next++] = From + I;
        }()), ...);

        return indexes;
      }(std::make_index_sequence<To - From + 1>{});

      if constexpr (dynamic_indexes.empty())
        return fixed_bytes;
      else
      {
        std::expected<std::size_t, err::ID> size = fixed_bytes;

        [&]<std::size_t... I>(std::index_sequence<I...>)
        {
          ((size = size.and_then([&](std::size_t total) -> std::expected<std::size_t, err::ID> {
            const auto& resolved = std::get<dynamic_indexes[I]>(m_frame.fields).policy_size.size;

            if (!resolved)
              return std::unexpected(err::ID::FrameNotReady);

            if (*resolved > std::numeric_limits<std::size_t>::max() - total)
              return std::unexpected(err::ID::FieldInvalidLength);

            return total + *resolved;
          })), ...);
        }(std::make_index_sequence<dynamic_indexes.size()>{});

        return size;
      }
    }

    std::optional<err::ID> validate_length()
    {
      const auto& length = traits::field_length(m_frame);
      if (!length.value)
        return err::ID::FrameLengthNotRead;

      auto actual = sum_field_sizes<length.from, length.to>();
      if (!actual)
        return actual.error();

      if (*actual != *length.value)
        return err::ID::FieldInvalidLength;

      return std::nullopt;
    }

    std::optional<err::ID> validate_checksum(ByteView data)
    {
      const auto& checksum = traits::field_checksum(m_frame);

      if (!checksum.value)
        return err::ID::ChecksumNotRead;

      std::expected<std::size_t, err::ID> from = std::size_t{0};
      if constexpr (checksum.from > 0)
        from = sum_field_sizes<0, checksum.from - 1>();
      if (!from)
        return from.error();

      auto to = sum_field_sizes<0, checksum.to>();
      if (!to)
        return to.error();

      auto bytes = data.subspan(*from, *to - *from);
      if (checksum.calculate(bytes) != *checksum.value)
        return err::ID::ChecksumInvalid;

      return std::nullopt;
    }

  };
}
