#pragma once

#include <cstddef>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/fields/elements.hpp>


namespace polyglot::traits
{
  //! Is the type a polyglot::field?
  template<typename T>
  inline constexpr bool is_field = false;

  //! True for every field.
  template<auto Id, typename Element>
  inline constexpr bool is_field<field<Id, Element>> = true;

  //! The number of fields that a tuple must have, which are those without the marker optional.
  template<typename... Fields>
  inline constexpr std::size_t required_count = (std::size_t{0} + ... + static_cast<std::size_t>(!concepts::is_optional<Fields>));

  //! Is the type a list?
  template<typename T>
  inline constexpr bool is_list = false;

  //! True for every list.
  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  inline constexpr bool is_list<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>> = true;

  //! Is the type a tuple?
  template<typename T>
  inline constexpr bool is_tuple = false;

  //! True for every tuple.
  template<typename SizePolicy, typename SplitPolicy, typename... Fields>
  inline constexpr bool is_tuple<tuple<SizePolicy, SplitPolicy, Fields...>> = true;

  //! Is the type a field, a list, or a tuple?
  template<typename T>
  inline constexpr bool is_container = is_field<T> || is_list<T> || is_tuple<T>;

  //! Is the type the contents of a frame?
  template<typename T>
  inline constexpr bool is_contents = false;

  //! True for every contents.
  template<typename... Messages>
  inline constexpr bool is_contents<contents<Messages...>> = true;

  //! Is the type a start marker?
  template<typename T>
  inline constexpr bool is_start = false;

  //! True for every start.
  template<auto... Bytes>
  inline constexpr bool is_start<start<Bytes...>> = true;

  //! Is the type a stop marker?
  template<typename T>
  inline constexpr bool is_stop = false;

  //! True for every stop.
  template<auto... Bytes>
  inline constexpr bool is_stop<stop<Bytes...>> = true;

  //! Is the type a delimiter?
  template<typename T>
  inline constexpr bool is_delimiter = false;

  //! True for every delimiter.
  template<auto... Bytes>
  inline constexpr bool is_delimiter<delimiter<Bytes...>> = true;

  //! Is the type a length?
  template<typename T>
  inline constexpr bool is_length = false;

  //! True for every length.
  template<std::size_t From, std::size_t To, std::size_t Size, typename Codec>
  inline constexpr bool is_length<length<From, To, Size, Codec>> = true;

  //! Is the type a checksum?
  template<typename T>
  inline constexpr bool is_checksum = false;

  //! True for every checksum.
  template<typename Value, std::size_t Size, std::size_t From, std::size_t To, typename Codec, auto Calculate>
  inline constexpr bool is_checksum<checksum<Value, Size, From, To, Codec, Calculate>> = true;

  //! Is the type a framing field?
  template<typename T>
  inline constexpr bool is_framing = is_start<T> || is_stop<T> || is_delimiter<T> || is_length<T> || is_checksum<T>;

  //! Is the type a bytes?
  template<typename T>
  inline constexpr bool is_bytes = false;

  //! True for every bytes.
  template<typename SizePolicy>
  inline constexpr bool is_bytes<bytes<SizePolicy>> = true;

  //! Is the type a value?
  template<typename T>
  inline constexpr bool is_value = false;

  //! True for every value.
  template<typename T, typename SizePolicy, typename Codec>
  inline constexpr bool is_value<value<T, SizePolicy, Codec>> = true;

  //! Is the type an enumeration?
  template<typename T>
  inline constexpr bool is_enum = false;

  //! True for every enumeration.
  template<typename T, typename SizePolicy, typename... Cases>
  inline constexpr bool is_enum<enumeration<T, SizePolicy, Cases...>> = true;

  //! Is the type an element without members?
  template<typename T>
  inline constexpr bool is_element = is_bytes<T> || is_value<T> || is_enum<T>;
}
