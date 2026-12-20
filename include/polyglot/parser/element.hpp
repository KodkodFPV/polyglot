#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <utility>
#include <algorithm>
#include <ranges>
#include <array>
#include <span>
#include <expected>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/range.hpp>
#include <polyglot/schema/traits/size_policy.hpp>


namespace polyglot::detail
{
  class ElementParser
  {
  public:
    using ByteView = std::span<const std::uint8_t>;

    template<typename Policy>
    std::expected<std::size_t, err::ID> process(ByteView data, Bytes<Policy>& bytes)
    {
      auto result = size(data, bytes.policy_size);
      if (!result)
        return std::unexpected(result.error());

      bytes.value = result->bytes;
      if constexpr (!traits::is_size_policy_fixed<Policy>)
        bytes.policy_size.size = result->consumed;

      return result->consumed;
    }

    template<typename T, typename Policy, typename Codec>
    std::expected<std::size_t, err::ID> process(ByteView data, Value<T, Policy, Codec>& value)
    {
      auto result = size(data, value.policy_size);
      if (!result)
        return std::unexpected(result.error());

      auto decoded = value.codec.decode(result->bytes);
      if (!decoded)
        return std::unexpected(decoded.error());

      value.value = std::move(*decoded);
      if constexpr (!traits::is_size_policy_fixed<Policy>)
        value.policy_size.size = result->consumed;

      return result->consumed;
    }

    template<typename T, typename Policy, typename... Cases>
      requires traits::is_size_explicit_policy<Policy>
    std::expected<std::size_t, err::ID> process(ByteView data, Enum<T, Policy, Cases...>& field)
    {
      auto result = size(data, field.policy_size);
      if (!result)
        return std::unexpected(result.error());

      for (const auto& entry : field.entries)
      {
        if constexpr (traits::is_size_policy_fixed<Policy>)
        {
          if (!std::ranges::equal(result->bytes.first(entry.sequence.size()), entry.sequence))
            continue;
          if (!std::ranges::all_of(result->bytes.subspan(entry.sequence.size()), [](std::uint8_t byte) { return byte == 0; }))
            continue;
        }
        else
        {
          if (!std::ranges::equal(result->bytes, entry.sequence))
            continue;

          field.policy_size.size = result->consumed;
        }

        field.value = entry.value;

        return result->consumed;
      }

      return std::unexpected(err::ID::FieldInvalidEnum);
    }

    template<typename T, typename... Cases>
    std::expected<std::size_t, err::ID> process(ByteView data, Enum<T, size::ShortestMatch, Cases...>& field)
    {
      for (const auto& entry : field.entries)
      {
        const auto match = std::ranges::mismatch(data, entry.sequence);

        if (match.in2 != entry.sequence.end())
        {
          if (match.in1 == data.end())
            return std::unexpected(err::ID::FrameNotReady);

          continue;
        }

        field.value = entry.value;
        field.policy_size.size = entry.sequence.size();
        return entry.sequence.size();
      }

      return std::unexpected(err::ID::FieldInvalidEnum);
    }

    template<typename T, typename... Cases>
    std::expected<std::size_t, err::ID> process(ByteView complete_region, Enum<T, size::LongestMatch, Cases...>& field)
    {
      for (const auto& entry : field.entries | std::views::reverse)
      {
        const auto match = std::ranges::mismatch(complete_region, entry.sequence);
        if (match.in2 != entry.sequence.end())
          continue;

        field.value = entry.value;
        field.policy_size.size = entry.sequence.size();
        return entry.sequence.size();
      }

      return std::unexpected(err::ID::FieldInvalidEnum);
    }

  private:
    struct FieldBytes
    {
      ByteView    bytes;
      std::size_t consumed;
    };

    using FieldSize = std::expected<FieldBytes, err::ID>;

    template<std::size_t N>
    FieldSize size(ByteView data, polyglot::size::Fixed<N>& policy)
    {
      if (data.size() < policy.size)
        return std::unexpected(err::ID::FrameNotReady);

      return FieldBytes{data.first(policy.size), policy.size};
    }

    template<std::size_t N, typename Codec>
    FieldSize size(ByteView data, polyglot::size::Dynamic<N, Codec>& policy)
    {
      const auto prefix_size = policy.payload_size_field_size;
      if (data.size() < prefix_size)
        return std::unexpected(err::ID::FrameNotReady);

      auto decoded = policy.codec.decode(data.first(prefix_size));
      if (!decoded || !std::in_range<std::size_t>(*decoded))
        return std::unexpected(err::ID::FieldInvalidLength);

      const auto value_size = static_cast<std::size_t>(*decoded);
      if (value_size > std::numeric_limits<std::size_t>::max() - prefix_size)
        return std::unexpected(err::ID::FieldInvalidLength);
      if (data.size() - prefix_size < value_size)
        return std::unexpected(err::ID::FrameNotReady);

      return FieldBytes{data.subspan(prefix_size, value_size), prefix_size + value_size};
    }

    template<auto... Bytes>
    FieldSize size(ByteView data, polyglot::size::Terminated<Bytes...>& policy)
    {
      const auto found = std::ranges::search(data, policy.terminator_sequence);
      if (found.empty())
        return std::unexpected(err::ID::FrameNotReady);

      const auto value_size = static_cast<std::size_t>(found.begin() - data.begin());
      return FieldBytes{data.first(value_size), value_size + policy.terminator_size};
    }

    FieldSize size(ByteView complete_region, polyglot::size::ToRegionEnd&)
    {
      return FieldBytes{complete_region, complete_region.size()};
    }
  };
}
