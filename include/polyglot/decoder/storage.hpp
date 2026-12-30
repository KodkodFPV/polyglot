#pragma once

#include <cstdint>
#include <cstddef>
#include <array>
#include <string_view>
#include <span>
#include <optional>
#include <variant>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/traits/position.hpp>


namespace polyglot::detail
{
  //! What the decoder stores for each kind of field. The type of a storage names its element.
  template<typename T>
  struct storage;

  // Elements
  //! The received bytes, or nothing at an omitted position.
  template<typename Policy>
  struct storage<bytes<Policy>>
  {
    std::optional<std::span<const std::uint8_t>> value;
  };

  //! The decoded value, or nothing at an omitted position.
  template<typename T, typename Policy, typename Codec>
  struct storage<value<T, Policy, Codec>>
  {
    std::optional<T> value;
  };

  //! The decoded text, or nothing at an omitted position.
  template<typename Policy, typename Codec>
  struct storage<value<std::string_view, Policy, Codec>>
  {
    std::optional<std::string_view> value;
    const size::active_quote*       quote = nullptr; // The quote whose escapes the text still holds, or null.
  };

  //! The value of the received case, or nothing at an omitted position.
  template<typename T, typename Policy, typename... Cases>
  struct storage<enumeration<T, Policy, Cases...>>
  {
    std::optional<T> value;
  };
  // ========

  // Framing fields
  //! A start has no value.
  template<auto... Bytes>
  struct storage<start<Bytes...>> {};

  //! A stop has no value.
  template<auto... Bytes>
  struct storage<stop<Bytes...>> {};

  //! A delimiter has no value.
  template<auto... Bytes>
  struct storage<delimiter<Bytes...>> {};

  //! The received number of bytes.
  template<std::size_t From, std::size_t To, std::size_t N, typename Codec>
  struct storage<length<From, To, N, Codec>>
  {
    std::optional<std::size_t> value;
  };

  //! The received checksum.
  template<typename Value, std::size_t N, std::size_t From, std::size_t To, typename Codec, auto Calculate>
  struct storage<checksum<Value, N, From, To, Codec, Calculate>>
  {
    std::optional<Value> value;
  };
  // ==============

  // Containers
  //! Functions for the storage of an element accept that of a field with one as well.
  template<auto Id, typename Element>
  struct storage<field<Id, Element>> : storage<Element> {};

  //! The members of a tuple, in the order of the schema. An absent field is stored like an omitted one, so the marker optional makes no difference here.
  template<typename SizePolicy, typename SplitPolicy, typename... Fields>
  struct storage<tuple<SizePolicy, SplitPolicy, Fields...>>
  {
    std::tuple<storage<typename Fields::element_type>...> members{};
  };

  //! The parsed elements of a list, and their number.
  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  struct storage<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>
  {
    std::array<storage<Element>, MaxNum> elements{};
    std::size_t                          count = 0;
  };

  //! The fields of a message, in the order of the schema.
  template<typename MatchPolicy, typename... Fields>
  struct storage<content<MatchPolicy, Fields...>>
  {
    std::tuple<storage<Fields>...> members{};
  };

  //! The message that the frame carries.
  template<typename... Messages>
  struct storage<contents<Messages...>>
  {
    // Holds an empty first message until the decoder selects one.
    std::variant<storage<Messages>...> active{};
  };

  //! The fields of a frame, in the order of the schema.
  template<typename... Fields>
  struct storage<frame<Fields...>>
  {
    std::tuple<storage<Fields>...> members{};
  };
  // ==========

  //! The storage of a text, or of a field with one.
  template<typename T>
  concept is_text = requires(const T& result) { result.quote; };

  //! The field of a frame, a tuple, or a message with this ID.
  template<auto Id, typename Container>
    requires (traits::position_id<Id, Container> != traits::npos)
  constexpr const auto& get_field(const storage<Container>& container)
  {
    return std::get<traits::position_id<Id, Container>>(container.members);
  }

  //! Clearing an omitted or unreached position must not leave an earlier result visible.
  template<typename Element>
  constexpr void clear(storage<Element>& result)
  {
    if constexpr (requires { result.value; })
    {
      result.value.reset();

      if constexpr (is_text<storage<Element>>)
        result.quote = nullptr;
    }
    else if constexpr (requires { result.count; })
    {
      result.count = 0;

      for (auto& child : result.elements)
        clear(child);
    }
    else if constexpr (requires { result.members; })
      std::apply([](auto&... members) { (clear(members), ...); }, result.members);
  }
}
